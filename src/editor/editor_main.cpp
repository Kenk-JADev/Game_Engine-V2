// ============================================================================
//  RuneEditor - eigenständiger Scene-Editor (Etappe 17, Variante B).
//
//  Der Editor ist KEIN Teil der Game-Engine: Er ist ein eigenes Programm mit
//  nativen Windows-Steuerelementen (Werkzeug-Palette, Objektliste,
//  Eigenschaften-Feldern) und einem 3D-Viewport als Vorschau. Er arbeitet
//  ausschliesslich auf den Kartendaten (JSON) — Spiellogik (Physik, Events,
//  NPCs, Interpreter) existiert hier nicht und kann daher nichts kaputtmachen.
//
//  Eingebettetes CRuby erzeugt beim Start prozedurale Texturen und prüft
//  auf Wunsch Ruby-/RGSS-Syntax im Script-Editor, ohne diesen Code auszuführen.
//
//  Layout:
//    +--------------------------------------------------------------+
//    | Menüleiste (Datei / Karte / Ansicht / Hilfe)                |
//    | Werkzeuge |     3D-Viewport             | Objekte            |
//    | (Prefabs) |  freie Kamera, Klicken =    | (Liste)            |
//    | Buttons   |  Setzen/Auswählen          | Eigenschaften      |
//    |--------------------------------------------------------------|
//    | Statusleiste                                                 |
//    +--------------------------------------------------------------+
// ============================================================================

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <windowsx.h>
#include <wincodec.h>
#include <shellapi.h>
#include <richedit.h>   // B6: Syntaxfarben im Script-Editor (RichEdit)

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>   // Etappe 19k.2: std::atof (Block-Zonen-Feld)
#include <cstring>
#include <cwchar>
#include <functional>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

#include "app.h"
#include "core/log.h"
#include "core/project_assets_win.h"
#include "core/sound.h"
#include "core/win_path.h"
#include "core/win_project_cli.h"
#include "editor/asset_catalog.h"
#include "editor/atomic_file_win.h"
#include "editor/json.h"
#include "editor/database_form.h"
#include "editor/database_catalog.h"
#include "editor/database_layout.h"
#include "editor/event_command_catalog.h"
#include "editor/event_command_layout.h"
#include "editor/event_numbered_registry.h"
#include "editor/event_command_settings.h"
#include "editor/document_store_win.h"
#include "editor/encounter_check.h"
#include "editor/issue_rules.h"      // B8: sichtbare MapCheck-Regeln (F10)
#include "editor/encounter_form.h"
#include "editor/event_form.h"
#include "editor/event_clipboard.h"   // B4: Rechtsklick-Kopieren/Einfügen
#include "editor/event_templates.h"   // XP: neue Events aus gebrauchsfertigen Vorlagen
#include "editor/event_page_preview.h" // B4: Seitenvorschau (Trigger + Bedingungen)
#include "editor/event_command_list.h" // B4: Befehlsliste filtern/Mehrfachauswahl/Umsortieren
#include "editor/event_command_list_editor.h" // B4: grafische Listen-Editoren (Zeilenmodell)
#include "editor/event_view_win.h"
#include "editor/tileset_layout.h"   // B5: Inhaltsfläche des Tileset-Dialogs (F7)
#include "editor/script_layout.h"    // B5: Reflow-Layout des Script-Editors (F11)
#include "editor/script_syntax.h"    // B6: RGSS-Tokenizer und Palette
#include "editor/script_search.h"    // B6: Suche über alle Scripts
#include "editor/script_error.h"     // B6: Fehlerzeile aus Prüfung und Backtrace
#include "editor/script_list_ops.h"  // B6: Scriptliste kopieren/einfügen/umhängen
#include "editor/map_dialog_layout.h" // B5: Inhaltsflächen F2 / Neue Karte
#include "editor/event_rules.h"
#include "editor/listbox_win.h"
#include "editor/map_tree.h"
#include "editor/map_tree_document.h"
#include "editor/map_tree_icons.h"
#include "editor/map_tree_rows.h"
#include "editor/main_layout.h"
#include "editor/editor_settings.h"   // B1/B9: gemerkte Aufteilung/Fensterplatz
#include "editor/inspector_context.h"
#include "editor/xp_default_scripts.h"
#include "editor/editor_modes.h"
#include "editor/editor_camera.h"
#include "editor/icon_alpha.h"
#include "editor/brush_tools.h"
#include "editor/main_panel_win.h"
#include "editor/main_tree_win.h"
#include "editor/map_document.h"
#include "editor/map_interaction.h"
#include "editor/map_area_clipboard.h"
#include "editor/event_npc_list.h"
#include "editor/object_list_view.h"
#include "editor/prefab_custom.h"
#include "editor/prefab_preview.h"
#include "editor/script_document.h"
#include "editor/map_props_form.h"
#include "editor/material_document.h"
#include "editor/number_format.h"
#include "editor/object_props_form.h"
#include "editor/placement_form.h"
#include "editor/playtest_guard.h"
#include "editor/colors_layout.h"
#include "editor/dialog_layout.h"
#include "editor/document_snapshot.h"
#include "editor/first_run_layout.h"
#include "editor/help_context.h"
#include "editor/help_layout.h"
#include "editor/help_text.h"
#include "editor/playtest_layout.h"
#include "editor/playtest_options.h"
#include "editor/shortcut_catalog.h"
#include "editor/tooltip_catalog.h"
#include "editor/undo_history.h"
#include "editor/playtest_win.h"
#include "editor/project_scan_win.h"
#include "editor/terrain_preview.h"
#include "editor/texture_path.h"
#include "editor/texture_preview.h"
#include "editor/tileset_grid.h"
#include "editor/tile_form.h"
#include "gfx/camera.h"      // nur fuer Kamera-Konstanten, falls noetig
#include "gfx/renderer.h"
#include "math/math.h"
#include "ruby/vm.h"
#include "world/terrain.h"

namespace rune::editor {

// ------------------------------------------------------------ Steuer-IDs
enum {
    ID_MENU_SAVE      = 100,
    ID_MENU_EXIT      = 101,
    ID_MENU_RESETCAM  = 102,
    ID_MENU_HELP      = 103,
    ID_MENU_MAPPROPS  = 104,
    ID_MENU_MAPNEW    = 105,
    ID_MENU_MAPDEL    = 106,
    ID_MENU_EVENTS    = 107,
    ID_MENU_SCRIPTS   = 108,
    ID_MENU_IMPORT_TEX = 109,
    ID_MENU_MATERIALS = 110,
    ID_MENU_DATABASE  = 111,
    ID_MENU_SOUNDTEST = 112,   // Etappe 17h
    ID_MENU_PLAYTEST  = 113,   // Etappe 17h
    ID_MENU_PROJECT   = 114,   // Etappe 18b: Projekt wechseln...
    ID_MENU_TILESET   = 115,   // Etappe 18c: Tileset-Editor...
    ID_MENU_PROBLEMS  = 116,   // Etappe 18h: Probleme-Dialog (Backlog)
    ID_MENU_PLACEMENT = 117,   // Etappe 19n: NPCs, Schilder und Objekte
    ID_MENU_MAPS_MORE  = 118,   // Trennleiste auch ohne Maus verstellen
    ID_MENU_PALETTE_MORE = 119,
    ID_MENU_LAYOUT_RESET = 120,
    ID_MENU_LAYER_TERRAIN = 121, // Etappe 30: Menü „Modus“ wie XP-Ebenen
    ID_MENU_LAYER_OBJECTS = 122,
    ID_MENU_LAYER_EVENTS  = 123,
    ID_MENU_SCALE_NEAR    = 124, // Etappe 30: Menü „Maßstab“ wie XP 1/1..1/4
    ID_MENU_SCALE_MID     = 125,
    ID_MENU_SCALE_FAR     = 126,
    ID_MENU_INSPECTOR     = 127, // B1: rechte Spalte ein-/ausblenden
    ID_MENU_SIDE_WIDER    = 128, // B1: Seitenleisten breiter/schmaler (gemerkt)
    ID_MENU_SIDE_NARROWER = 129,
    ID_MENU_EDIT_UNDO     = 130, // B2: Menü „Bearbeiten"
    ID_MENU_EDIT_REDO     = 131,
    ID_MENU_EDIT_CUT      = 132,
    ID_MENU_EDIT_COPY     = 133,
    ID_MENU_EDIT_PASTE    = 134,
    ID_MENU_EDIT_DELETE   = 135,
    ID_MENU_LOG       = 136,   // B8: Log-Ansicht (letzte Logzeilen, Schwere-Filter)
    ID_MENU_PLAYTEST_OPTIONS = 137, // B8: Playtest-Optionen (Umschalt+F4)
    ID_MENU_SHORTCUTS = 138,   // B9: Kürzel-Übersicht (Umschalt+F1)
    ID_MENU_UNDO_HISTORY = 139,// B9: sichtbarer Undo-Verlauf (Strg+Umschalt+H)
    ID_MENU_COLORS = 140,      // B9: Farben der 3D-Marker
    ID_MENU_FIRST_RUN = 141,   // B9: geführter Erststart
    ID_MENU_HELP_CONTEXT = 142,// B9: Hilfe zu den Dialogen (F1 im Dialog)
    ID_MENU_TOP_DOWN = 143,    // XP-Draufsicht auf dem 3D-Gelände (Strg+0)
    ID_MENU_FOCUS_SELECTION = 144, // Auswahl zentrieren (F)
    ID_MENU_MAP_BASE  = 200,   // dynamische Karten-Einträge danach

    IDC_PREFAB_LIST   = 3001,
    IDC_BTN_PLACE     = 3002,
    IDC_BTN_SELECT    = 3003,
    IDC_BTN_ROTATE    = 3004,
    IDC_BTN_DELETE    = 3005,
    IDC_BTN_DUPLICATE = 3006,
    IDC_BTN_MOVE      = 3007,
    IDC_BTN_UNDO      = 3008,
    IDC_BTN_REDO      = 3009,
    IDC_BTN_PAINT     = 3026,   // Etappe 18e: Boden malen (Splat-Pinsel)
    IDC_OBJ_LIST      = 3010,
    IDC_ED_X          = 3011,
    IDC_ED_Z          = 3012,
    IDC_ED_ROT        = 3013,
    IDC_BTN_APPLY     = 3014,
    IDC_VIEWPORT      = 3015,
    IDC_STATUSBAR     = 3016,
    // Etappe 18j: Timer, der während des interaktiven Resizes rendert.
    IDT_RESIZE        = 1,
    IDC_LBL_TOOLS     = 3017,
    IDC_LBL_OBJECTS   = 3018,
    IDC_GRP_PROPS     = 3019,
    IDC_LBL_X         = 3020,
    IDC_LBL_Z         = 3021,
    IDC_LBL_ROT       = 3022,
    IDC_ED_TEX        = 3023,
    IDC_LBL_TEX       = 3024,
    IDC_TOOLBAR       = 3025,
    // Kartenbaum unter der Palette; die Karten bleiben direkte Fensterkinder.
    IDC_MAPTREE       = 3027,
    IDC_LBL_MAPS      = 3028,
    IDC_BTN_HEIGHT    = 3029,
    IDC_BTN_SHAPE_PEN     = 3043, // B2: Zeichenwerkzeuge wie XP
    IDC_BTN_SHAPE_RECT    = 3044,
    IDC_BTN_SHAPE_ELLIPSE = 3045,
    IDC_BTN_SHAPE_FILL    = 3046, // XP: Füllwerkzeug (hier: ganze Bodenschicht)
    IDC_GRP_TOOL      = 3030,
    IDC_GRP_PREFAB    = 3031,
    IDC_GRP_ACT       = 3032,
    IDC_LBL_PROPS_HINT = 3033,
    IDC_PANEL_PALETTE = 3034,
    IDC_PANEL_INSPECTOR = 3035,
    IDC_MAP_NEW_BUTTON = 3036,
    IDC_MAP_PROPS_BUTTON = 3037,
    IDC_BTN_INSP_PLACEMENT = 3038, // Etappe 27b: leitet auf ID_MENU_PLACEMENT (F5)
    IDC_BTN_INSP_EVENTS    = 3039, // Etappe 27b: leitet auf ID_MENU_EVENTS (F6)
    IDC_MARKER_LIST       = 3040, // Etappe 38: Event-/NPC-Liste
    IDC_LBL_MARKERS       = 3041,
    IDC_BTN_ERROR         = 3042, // Etappe 38: Fehlerindicator oben rechts
    ID_CTX_PLACE      = 3120,
    ID_CTX_FOCUS      = 3121,
    ID_CTX_DUP        = 3122,
    ID_CTX_DEL        = 3123,
    ID_CTX_PLAYER_START = 3124,
    ID_CTX_EDIT       = 3125,   // B4: Event-Kontextmenü
    ID_CTX_COPY       = 3126,
    ID_CTX_PASTE      = 3127,
    ID_CTX_NEW        = 3128,
    ID_CTX_DROP_TERRAIN = 3129, // Y-Versatz entfernen, Terrainhöhe bleibt dynamisch
    ID_CTX_TEMPLATE_BASE = 3140, // vier Event-Vorlagen: Text, Truhe, Tür, Schalter
    // Kontextmenü des Kartenbaums (postet als WM_COMMAND an main_proc)
    IDM_TREE_PROPS    = 3110,
    IDM_TREE_NEW      = 3111,
    IDM_TREE_RENAME   = 3112,
    IDM_TREE_DELETE   = 3113,
    // Z8: Kartenbaum-Hierarchie wie XP (Einrücken/Ausrücken)
    IDM_TREE_INDENT   = 3114,
    IDM_TREE_OUTDENT  = 3115,
    IDM_TREE_SETSTART = 3116,   // B3: Karte als Projekt-Startkarte festlegen
    IDM_TREE_NEWCHILD = 3117,   // B3: Neue Karte als Unterkarte der markierten Karte
    IDM_TREE_COPY     = 3118,   // B3: Karte kopieren
    IDM_TREE_PASTE    = 3119,   // B3: kopierte Karte einfügen
    IDM_TREE_GROUP_NEW = 3120,  // B3: Gruppe (Ordner) anlegen
    IDM_TREE_GROUP_DISSOLVE = 3121,   // B3: Gruppe auflösen, Karten behalten
    IDM_TREE_SELECT_ALL = 3122, // B3: alle Zeilen auswählen
    IDM_TREE_ICON_BASE = 3130,  // B3: Karten-Icon wählen (5 Einträge danach)
};

// ------------------------------------------------------------ Prefabs
struct PrefabPart {
    math::Vec3 d;          // Versatz relativ zur Standfläche
    math::Vec3 s;          // Grösse
    uint32_t   c = 0xFFFFFF;
    std::string tex;       // Name statt Slot: Projekt-Overrides können wechseln
    float      tile = 0.0f;
};

struct Prefab {
    std::string id;
    std::string name;
    std::vector<PrefabPart> parts;
    float radius = 0.0f;   // grober Bodenradius (Nahe-Löschung, Anzeige)
};

// Das vollständige Materialdokument und seine sicheren Ansichten liegen in
// editor/material_document.h; unbekannte Einträge bleiben im JSON erhalten.

// ------------------------------------------------------------
//  Eigene Fenster-Icons (Etappe 18a): klein 16x16 und gross 32x32,
//  prozedural gezeichnet - kein Ressourcen-File, wie bei der Toolbar.
//  Editor: gelber Runenstein auf dunklem Grund; Spiel teilt sich das
//  Symbol (main.cpp ruft dieselbe Idee mit blauem Kristall).
// ------------------------------------------------------------

// Zeichnet das Editor-Icon (Runenstein) in ein HDC der Grösse sz.
void draw_icon_editor(HDC dc, int sz) {
    HBRUSH bg = CreateSolidBrush(RGB(24, 32, 46));
    RECT rc{ 0, 0, sz, sz };
    FillRect(dc, &rc, bg);
    DeleteObject(bg);

    // Runenstein: grauer Block mit gelber Rune.
    HBRUSH face  = CreateSolidBrush(RGB(150, 148, 140));
    HPEN   edge  = CreatePen(PS_SOLID, 1, RGB(70, 68, 64));
    HGDIOBJ op = SelectObject(dc, edge);
    HGDIOBJ ob = SelectObject(dc, face);
    Rectangle(dc, sz / 6, sz / 8, 5 * sz / 6, 7 * sz / 8);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(face);
    DeleteObject(edge);

    // Rune: Winkel-Schriftzug aus dicken gelben Linien.
    HPEN rune = CreatePen(PS_SOLID, std::max(1, sz / 8), RGB(255, 210, 70));
    HGDIOBJ orr = SelectObject(dc, rune);
    const int cx = sz / 2;
    const int cy = sz / 2;
    MoveToEx(dc, cx - sz / 5, cy + sz / 4, nullptr);
    LineTo(dc, cx - sz / 5, cy - sz / 4);          // Schaft
    LineTo(dc, cx + sz / 6, cy - sz / 12);         // Schräge oben
    MoveToEx(dc, cx - sz / 5, cy, nullptr);
    LineTo(dc, cx + sz / 6, cy + sz / 4);          // Bein
    SelectObject(dc, orr);
    DeleteObject(rune);
}

// Ein Icon einer Grösse aus einer Zeichenfunktion erzeugen.
// 18a-Fix: CreateIconIndirect verlangt eine ECHT monochrome Maske -
// CreateCompatibleBitmap erzeugt ein Farb-Bitmap, das als Maske
// undefiniert ist und den Titelzeichnungs-Pfad zum Absturz bringen
// kann. Zusätzlich wird das Farb-Bitmap als 32bpp-DIB mit Alpha=255
// angelegt: DWM wertet uninitialisierte Alpha-Bytes als Transparenz.
HICON make_icon(void (*draw)(HDC, int), int sz) {
    HDC screen = GetDC(nullptr);

    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = sz;
    bi.bmiHeader.biHeight = -sz;   // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HDC mem = CreateCompatibleDC(screen);
    HGDIOBJ old = SelectObject(mem, bmp);
    draw(mem, sz);
    SelectObject(mem, old);
    // Alle Pixel opak (GDI schreibt kein Alpha in DIB-Sections).
    unsigned char* px = static_cast<unsigned char*>(bits);
    for (int i = 3; i < sz * sz * 4; i += 4) px[i] = 0xFF;
    DeleteDC(mem);

    HBITMAP mask = CreateBitmap(sz, sz, 1, 1, nullptr);   // echte Mono-Maske
    HDC mdc = CreateCompatibleDC(screen);
    HGDIOBJ om = SelectObject(mdc, mask);
    RECT rc{ 0, 0, sz, sz };
    FillRect(mdc, &rc, reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
    SelectObject(mdc, om);
    DeleteDC(mdc);

    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmMask = mask;
    ii.hbmColor = bmp;
    HICON icon = CreateIconIndirect(&ii);

    DeleteObject(bmp);
    DeleteObject(mask);
    ReleaseDC(nullptr, screen);
    return icon;
}

// Beide Fenster-Icons (klein + gross) setzen.
void set_window_icons(HWND win, void (*draw)(HDC, int)) {
    HICON big = make_icon(draw, 32);
    HICON small = make_icon(draw, 16);
    SendMessageW(win, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(big));
    SendMessageW(win, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(small));
}

// ------------------------------------------------------------ Editor-Zustand
enum class MapTreeActionKind { None, Properties, Context, New };

struct MapTreeAction {
    MapTreeActionKind kind = MapTreeActionKind::None;
    int index = -1;
    std::uint64_t project_epoch = 0;
    std::string file;
    LPARAM position = 0;
};

struct Editor {
    HWND main = nullptr;
    HWND view = nullptr;
    HWND status = nullptr;
    HWND list_prefab = nullptr;
    HWND map_tree = nullptr;      // links unter der Palette
    HWND list_objs = nullptr;
    HWND list_markers = nullptr;  // Etappe 38: Events/NPCs
    bool syncing_marker_list = false;
    HWND btn_error = nullptr;     // Etappe 38: Fehlerindicator
    MainPanel palette;
    MainPanel inspector;
    MainWindowLayout main_layout;
    unsigned main_dpi = 96;
    int wanted_map_height = MAIN_DEFAULT_MAP_HEIGHT;
    // B1/B9: Benutzereinstellungen (editor_settings.json in der Engine-Wurzel).
    rune::editor::EditorSettings settings;
    int scale_index = 1;             // Maßstab-Menü: 0 nah, 1 mittel, 2 weit
    bool tool_ready = false;         // erst nach set_mode: Werkzeug/Ebene merken
    bool splitter_drag = false;
    int splitter_grab = 0;
    bool map_props_compact = false;
    HWND ed_x = nullptr;
    HWND ed_z = nullptr;
    HWND ed_rot = nullptr;
    HWND ed_tex = nullptr;
    HFONT font = nullptr;          // Schrift der bestehenden Dialoge
    HFONT main_font = nullptr;     // eigene DPI-skalierte Hauptfenster-Schrift
    HMENU menu = nullptr;
    HMENU menu_map = nullptr;      // Karten-Untermenü (dynamisch)
    HMENU menu_draw = nullptr;     // B2: Zeichnen-Menü (Stift/Rechteck/Ellipse)
    HMENU menu_edit = nullptr;     // B2: Bearbeiten-Menü (Undo/Cut/Copy/Paste)
    HWND   props_dlg = nullptr;    // offener Dialog (moduslos)
    int    dlg_mode = 0;           // 1 = Eigenschaften, 2 = Neue Karte

    gfx::Renderer*  renderer = nullptr;
    world::Terrain* terrain = nullptr;
    std::string terrain_error;       // Fehler des letzten tatsächlichen Mesh-Aufbaus
    std::string terrain_warning;     // z.B. Einzeltextur statt Splat-Atlas
    bool terrain_memory_error = false; // setzt auch ohne String-Allokation einen sichtbaren Fehler
    bool terrain_field_warning = false;
    bool atmosphere_warning = false;

    std::string root;                 // Engine-Wurzel (übergeordnetes Verz.)
    std::string project_dir;          // z.B. projekte/dorf
    std::string project_name;

    std::vector<std::string> map_files;   // Dateinamen in maps/
    std::vector<std::string> map_names;   // Anzeigenamen
    std::vector<int> map_depth;           // Z8: Einrücktiefe im Kartenbaum
    // B3: Kartenbaum-Dokument (Zeilen mit Gruppen, Mehrfachauswahl, Icons).
    // map_files/map_names/map_depth bleiben die Karten-Sicht darauf; das
    // Dokument hält zusätzlich die Ordnerzeilen und die Auswahl.
    rune::editor::MapTreeDocument map_doc;
    std::string map_new_parent;           // B3: Eltern-Datei für "Neue Unterkarte" (leer = oberste Ebene)
    std::string map_clipboard;            // B3: kopierte Karten-Datei für Einfügen (leer = nichts kopiert)
    int cur_map = -1;
    std::uint64_t map_epoch = 0, project_epoch = 0; // auch A → B → A erkennen
    rune::editor::EditorLayer layer = rune::editor::EditorLayer::Objects; // Etappe 30
    HMENU menu_layer = nullptr, menu_scale = nullptr;

    JsonValue  map_root;              // ganze Karte (events/npcs bleiben drin)
    bool map_disk_present = false;
    std::string map_disk_text;        // gelesene/zuletzt gespeicherte Dateibytes
    JsonValue* objects = nullptr;     // zeigt in map_root

    std::vector<Prefab> prefabs;
    std::vector<std::string> tex_names;   // Texturnamen der Prefabs (+gras)
    int  sel_prefab = 0;
    int  sel_obj = -1;
    ObjectPropsForm object_form;
    bool object_field_editable[4] = {};
    bool syncing_object_list = false;
    bool object_selection_queued = false;
    bool object_selection_resolving = false;
    bool map_selection_queued = false;
    bool map_selection_resolving = false;
    MapTreeAction map_action;
    bool map_action_queued = false;
    bool data_prompt_active = false;
    bool object_selection_delayed = false;
    bool map_selection_delayed = false;
    bool map_menu_delayed = false;
    bool place_mode = true;
    bool move_mode = false;        // Verschieben-Werkzeug (Drag im Viewport)
    bool paint_mode = false;       // Etappe 18e: Boden-Malwerkzeug (Splats)
    bool height_mode = false;      // Etappe 18l: Berge/Senken malen
    float place_rot = 0.0f;        // Etappe 19c: Drehung der Platzier-Vorschau
    int  obj_sort_col = -1;        // Etappe 19c: Sortierspalte (-1 = Datenreihenfolge)
    bool obj_sort_asc = true;      // Etappe 19c: Sortierrichtung
    std::vector<int> obj_order;    // Etappe 19c: Listenzeile -> Index in objects
    HMENU ctx_obj = nullptr;       // Objektliste
    HMENU ctx_view = nullptr;      // Kartenfläche: Spielerstart und Objektaktionen
    HMENU ctx_event = nullptr;     // B4: Kartenfläche: Event-/NPC-Aktionen
    rune::editor::EventClipboard event_clipboard;   // B4: kopiertes Event
    JsonValue command_clipboard;   // B4: kopierter Befehl (leeres Objekt = nichts)
    MapMarkerSelection marker_selection;
    bool project_start_visible = false;
    double project_start_x = 0, project_start_z = 0;
    rune::editor::BrushShape brush_shape = rune::editor::BrushShape::Pen; // B2
    float stroke_anchor_x = 0.0f, stroke_anchor_z = 0.0f;  // Ziehecke der Form
    float paint_size = 8.0f;       // Brush-Grösse in Metern (Kantenlänge)
    std::string paint_tex = "weg"; // Textur des Pinsels
    bool dragging = false;         // gerade Objekt per Maus verschieben
    bool drag_undo_pushed = false; // erst bei der ersten echten Bewegung
    bool drag_pointer_moved = false;
    int  obj_drag = -1;            // Index des gezogenen Objekts
    int  drag_mouse_x = 0, drag_mouse_y = 0;
    float drag_y = 0.0f;           // Höhenebene des gezogenen Objekts
    float drag_anchor_x = 0.0f, drag_anchor_z = 0.0f, drag_grid = 1.0f;
    JsonValue drag_original;       // Werte vor dem ersten Drag-Schritt
    // XP-Auswahlwerkzeug: Bereich aufziehen und getroffene Elemente merken.
    bool area_selecting = false;
    float area_anchor_x = 0.0f, area_anchor_z = 0.0f;
    float area_current_x = 0.0f, area_current_z = 0.0f;
    MapAreaSelection area_selection;
    MapAreaClipboard area_clipboard;
    // Etappe 34: Pinselstrich (Boden/Höhe bei gedrückter Maus).
    bool stroke_active = false, stroke_changed = false, stroke_regen_pending = false;
    bool stroke_height = false, stroke_shift = false;
    float stroke_last_x = 0.0f, stroke_last_z = 0.0f;
    unsigned long long stroke_last_regen = 0;
    std::string stroke_before;     // ein Undo-Schnappschuss pro Strich
    // Etappe 34: Event-/NPC-Marker ziehen (XP: Event per Ziehen verschieben).
    bool marker_dragging = false, marker_drag_undo = false;
    int  marker_drag_kind = 0;     // 1 = Event, 2 = NPC (wie MapMarkerKind)
    size_t marker_drag_index = 0;
    double marker_start_x = 0.0, marker_start_z = 0.0;
    float marker_anchor_x = 0.0f, marker_anchor_z = 0.0f;
    // Z8: Schnappschüsse der GANZEN Karte (vor Aktion), nicht nur objects.
    // B9: mit Klartext-Namen je Schritt (sichtbarer Verlauf, undo_history.h).
    UndoHistory undo;
    float grid = 1.0f;
    bool  grid_off = false;         // G schaltet auf „aus": 0 = kein Rasterfang
    bool dirty = false;

    // Freie Kamera
    math::Vec3 cam_pos{ 0.0f, 12.0f, 26.0f };
    float cam_yaw = 0.0f;
    float cam_pitch = -0.55f;
    bool  cam_top_down = false;
    float cam_ortho_height = EDITOR_ORTHO_DEFAULT_HEIGHT;
    math::Vec3 perspective_cam_pos{};
    float perspective_cam_yaw = 0.0f;
    float perspective_cam_pitch = -0.55f;
    bool  look_drag = false;
    bool  look_moved = false;
    POINT right_down{};
    POINT last_mouse{};

    // Maus im Viewport (Client-Koordinaten) + Terrain-Treffer für Status/Geist
    float mouse_x = 0.0f, mouse_y = 0.0f;
    bool  hover_valid = false;
    math::Vec3 hover_pos{};

    float fps = 0.0f;
    int resize_ticks = 0;   // Etappe 18j: Frames aus dem Resize-Timer
    std::wstring status_mode = L"Bereit";
};

static Editor g;

// Etappe 36: Gemeinsame DPI-Umrechnung für die Dialoge, die ihre Steuerelemente
// noch in festen 96-DPI-Koordinaten anlegen. Maße sind logische Pixel; das
// Hauptfenster liefert den maßgeblichen DPI-Wert.
static unsigned ui_dpi() {
    return main_layout_dpi(g.main_dpi ? g.main_dpi : GetDpiForWindow(g.main));
}
static int ui_px(int value) { return main_layout_scale(value, ui_dpi()); }

// 0 heißt hier ausdrücklich „kein Rasterfang", nicht „ungültig". Pfeiltasten
// brauchen trotzdem eine winzige, endliche Schrittweite.
static float active_grid() { return g.grid_off ? 0.0f : g.grid; }
static float active_nudge_grid() { return g.grid_off ? 0.01f : g.grid; }
static bool selection_mode() {
    return !g.place_mode && !g.move_mode && !g.paint_mode && !g.height_mode;
}

static HFONT ui_dialog_font() {
    static HFONT font = nullptr;
    static unsigned font_dpi = 0;
    const unsigned dpi = ui_dpi();
    if (!font || font_dpi != dpi) {
        if (HFONT next = event_view_make_font(dpi)) {
            if (font) DeleteObject(font);
            font = next;
            font_dpi = dpi;
        }
    }
    return font ? font : g.font;
}

// Win32-Dünnschicht für die B8/B9-Dialoge (Außenmaße, DPI-Wechsel, Fonts).
// Die portablen Maße stehen in dialog_layout.h (oben auf Dateiebene).
#include "editor/dialog_win.h"

// Benachrichtigungen von ListView/TreeView zunächst beenden; Rückfragen und
// komplette Listen-Neubauten dürfen nicht innerhalb ihrer Callbacks laufen.
constexpr UINT WM_RECONCILE_OBJECT_SELECTION = WM_APP + 41;
constexpr UINT WM_OBJECT_LIST_FOCUS = WM_APP + 42;
constexpr UINT WM_OBJECT_LIST_CONTEXT = WM_APP + 43;
constexpr UINT WM_RECONCILE_MAP_SELECTION = WM_APP + 44;
constexpr UINT WM_REBUILD_MAP_MENU = WM_APP + 45;
constexpr UINT WM_TREE_ACTION = WM_APP + 46;
constexpr UINT WM_OBJECT_LIST_SORT = WM_APP + 48;
constexpr UINT WM_TREE_RENAME_WARNING = WM_APP + 49;
constexpr UINT WM_EVENT_SELECT_EVENT = WM_APP + 50;
constexpr UINT WM_EVENT_SELECT_PAGE = WM_APP + 51;
constexpr UINT WM_EVENT_SELECT_COMMAND = WM_APP + 52;
// Etappe 38: Listenauswahl erst außerhalb des ListView-Callbacks auflösen.
constexpr UINT WM_MARKER_LIST_FOCUS = WM_APP + 53;
constexpr UINT WM_MARKER_LIST_OPEN  = WM_APP + 54;

void event_requeue_selections();
void script_requeue_selection();
void maptree_schedule_action();

void cancel_splitter_drag() {
    const bool had_capture = g.splitter_drag;
    g.splitter_drag = false;
    if (had_capture && GetCapture() == g.main) ReleaseCapture();
}

void finish_brush_stroke();   // Etappe 34
void finish_marker_drag();    // Etappe 34

void cancel_object_drag() {
    // Etappe 34: Pinselstrich und Marker-Ziehen werden dabei ABGESCHLOSSEN
    // (Änderungen + ein Undo-Schritt bleiben), nicht verworfen.
    finish_brush_stroke();
    finish_marker_drag();
    const bool had_capture = g.dragging;
    g.dragging = false;
    g.drag_undo_pushed = false;
    g.drag_pointer_moved = false;
    g.obj_drag = -1;
    g.drag_original = JsonValue{};
    if (had_capture && GetCapture() == g.view) ReleaseCapture();
}

struct DataPromptWindows {
    HWND owner = nullptr;
    std::vector<HWND> disabled;
    bool failed = false;
};

BOOL CALLBACK collect_data_prompt_windows(HWND window, LPARAM param) {
    auto& state = *reinterpret_cast<DataPromptWindows*>(param);
    if (window != state.owner && IsWindowEnabled(window) &&
        (window == g.main || GetWindow(window, GW_OWNER) == g.main)) {
        // Keine C++-Exception aus einem Win32-Callback herauslaufen lassen.
        try { state.disabled.push_back(window); }
        catch (...) { state.failed = true; return FALSE; }
    }
    return TRUE;
}

// F3, Projektfenster usw. sind moduslos. Eine Daten-Rückfrage muss deshalb
// auch diese Fenster sperren, nicht nur ihren jeweiligen MessageBox-Owner.
// Zuvor gesperrte Fenster bleiben gesperrt (z. B. beim modalen F5-Dialog).
int data_prompt(HWND owner, const wchar_t* text, const wchar_t* title, UINT flags) {
    if (g.data_prompt_active) return IDCANCEL;
    cancel_splitter_drag();
    if (!owner || !IsWindow(owner) || !IsWindowEnabled(owner)) owner = g.main;
    DataPromptWindows windows;
    windows.owner = owner;
    g.data_prompt_active = true;
    if (!EnumThreadWindows(GetCurrentThreadId(), collect_data_prompt_windows,
                           reinterpret_cast<LPARAM>(&windows)) || windows.failed) {
        g.data_prompt_active = false;
        try { core::log_warn("Datenrückfrage: Fenster konnten nicht sicher gesperrt werden"); } catch (...) {}
        return IDCANCEL;
    }
    for (HWND window : windows.disabled) EnableWindow(window, FALSE);
    const int result = MessageBoxW(owner, text, title, flags);
    for (HWND window : windows.disabled) if (IsWindow(window)) EnableWindow(window, TRUE);
    g.data_prompt_active = false;
    if (g.object_selection_delayed) {
        g.object_selection_delayed = false;
        if (!g.object_selection_queued)
            g.object_selection_queued = PostMessageW(g.main, WM_RECONCILE_OBJECT_SELECTION, 0, 0) != 0;
    }
    if (g.map_selection_delayed) {
        g.map_selection_delayed = false;
        if (!g.map_selection_queued)
            g.map_selection_queued = PostMessageW(g.main, WM_RECONCILE_MAP_SELECTION, 0, 0) != 0;
    }
    if (g.map_menu_delayed) {
        g.map_menu_delayed = false;
        PostMessageW(g.main, WM_REBUILD_MAP_MENU, 0, 0);
    }
    event_requeue_selections();
    script_requeue_selection();
    maptree_schedule_action();
    return result;
}

// B5: kleiner modaler Zahlen-Dialog (z. B. „Change Maximum"). Baut eine
// DLGTEMPLATE im Speicher (Label + Edit + OK/Abbrechen); DialogBoxIndirectParam
// übernimmt Modalität, Fokus und Nachrichtenschleife. ES_NUMBER lässt nur
// Ziffern zu, der Wert wird als ganze Zahl zurückgegeben.
struct IntPromptState { int value = 0; bool ok = false; };

static INT_PTR CALLBACK int_prompt_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    IntPromptState* st = reinterpret_cast<IntPromptState*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (msg == WM_INITDIALOG) {
        st = reinterpret_cast<IntPromptState*>(lp);
        SetWindowLongPtrW(h, GWLP_USERDATA, lp);
        wchar_t buf[24];
        std::swprintf(buf, 24, L"%d", st->value);
        SetDlgItemTextW(h, 1001, buf);
        SendDlgItemMessageW(h, 1001, EM_SETSEL, 0, -1);
        SetFocus(GetDlgItem(h, 1001));
        return FALSE;   // Fokus selbst gesetzt
    }
    if (!st) return FALSE;
    if (msg == WM_COMMAND) {
        const int id = LOWORD(wp);
        if (id == IDOK) {
            wchar_t buf[24] = {};
            GetDlgItemTextW(h, 1001, buf, 24);
            st->value = static_cast<int>(std::wcstol(buf, nullptr, 10));
            st->ok = true;
            EndDialog(h, IDOK);
            return TRUE;
        }
        if (id == IDCANCEL) { st->ok = false; EndDialog(h, IDCANCEL); return TRUE; }
    }
    if (msg == WM_CLOSE) { st->ok = false; EndDialog(h, IDCANCEL); return TRUE; }
    return FALSE;
}

bool editor_prompt_int(HWND owner, const wchar_t* title, const wchar_t* label, int initial, int& out) {
    std::vector<BYTE> t;
    auto put16 = [&](WORD w) { t.insert(t.end(), reinterpret_cast<BYTE*>(&w), reinterpret_cast<BYTE*>(&w) + 2); };
    auto put32 = [&](DWORD d) { while (t.size() % 4) t.push_back(0); t.insert(t.end(), reinterpret_cast<BYTE*>(&d), reinterpret_cast<BYTE*>(&d) + 4); };
    auto putsz = [&](const wchar_t* s) { do { put16(static_cast<WORD>(*s)); } while (*s++); };
    auto item = [&](DWORD style, int x, int y, int cx, int cy, WORD id, WORD cls, const wchar_t* text) {
        while (t.size() % 4) t.push_back(0);   // DLGITEMTEMPLATE ist DWORD-ausgerichtet
        put32(style); put32(0);
        put16(static_cast<WORD>(x)); put16(static_cast<WORD>(y));
        put16(static_cast<WORD>(cx)); put16(static_cast<WORD>(cy));
        put16(id);
        put16(0xFFFF); put16(cls);              // vordefinierte Klasse (Atom)
        if (text) putsz(text); else put16(0x0000);
        put16(0);                               // keine Erzeugungsdaten
    };
    put32(DS_SETFONT | DS_MODALFRAME | DS_CENTER | WS_POPUP | WS_CAPTION | WS_SYSMENU);
    put32(0);                                   // dwExtendedStyle
    put16(4);                                   // vier Steuerelemente
    put16(0); put16(0); put16(220); put16(74);  // x, y, cx, cy in Dialog-Einheiten
    put16(0); put16(0);                         // kein Menü, Standardklasse
    putsz(title);
    put16(8); putsz(L"MS Shell Dlg");           // DS_SETFONT: Punktgröße + Schrift
    item(SS_LEFT | WS_GROUP, 8, 8, 204, 18, 1002, 0x0082, label);
    item(ES_NUMBER | ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 8, 30, 204, 14, 1001, 0x0081, nullptr);
    item(BS_DEFPUSHBUTTON | WS_TABSTOP, 100, 52, 50, 14, IDOK, 0x0080, L"OK");
    item(BS_PUSHBUTTON | WS_TABSTOP, 158, 52, 54, 14, IDCANCEL, 0x0080, L"Abbrechen");

    IntPromptState st{ initial, false };
    const INT_PTR res = DialogBoxIndirectParamW(GetModuleHandleW(nullptr),
        reinterpret_cast<const DLGTEMPLATE*>(t.data()), owner, int_prompt_proc,
        reinterpret_cast<LPARAM>(&st));
    if (res == IDOK && st.ok) { out = st.value; return true; }
    return false;
}

// B6: kleiner modaler Text-Dialog für mehrzeilige Eingabe — gedacht zum
// Einfügen der Meldung aus „Rune3D - Script-Fehler“ (Strg+G im Script-Editor).
// Gleicher Aufbau wie editor_prompt_int, nur mit ES_MULTILINE und mehr Höhe.
struct TextPromptState { std::wstring value; bool ok = false; };

static INT_PTR CALLBACK text_prompt_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    TextPromptState* st = reinterpret_cast<TextPromptState*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (msg == WM_INITDIALOG) {
        st = reinterpret_cast<TextPromptState*>(lp);
        SetWindowLongPtrW(h, GWLP_USERDATA, lp);
        SetDlgItemTextW(h, 1001, st->value.c_str());
        SendDlgItemMessageW(h, 1001, EM_SETLIMITTEXT, 65536, 0);
        SendDlgItemMessageW(h, 1001, EM_SETSEL, 0, -1);
        SetFocus(GetDlgItem(h, 1001));
        return FALSE;
    }
    if (!st) return FALSE;
    if (msg == WM_COMMAND) {
        const int id = LOWORD(wp);
        if (id == IDOK) {
            const int length = static_cast<int>(SendDlgItemMessageW(h, 1001, WM_GETTEXTLENGTH, 0, 0));
            if (length < 0) { st->ok = false; EndDialog(h, IDCANCEL); return TRUE; }
            std::wstring text(static_cast<size_t>(length) + 1, L'\0');
            const int copied = GetDlgItemTextW(h, 1001, text.data(), length + 1);
            text.resize(static_cast<size_t>(std::max(0, copied)));
            st->value = std::move(text);
            st->ok = true;
            EndDialog(h, IDOK);
            return TRUE;
        }
        if (id == IDCANCEL) { st->ok = false; EndDialog(h, IDCANCEL); return TRUE; }
    }
    if (msg == WM_CLOSE) { st->ok = false; EndDialog(h, IDCANCEL); return TRUE; }
    return FALSE;
}

bool editor_prompt_text(HWND owner, const wchar_t* title, const wchar_t* label,
                        const std::wstring& initial, std::wstring& out) {
    std::vector<BYTE> t;
    auto put16 = [&](WORD w) { t.insert(t.end(), reinterpret_cast<BYTE*>(&w), reinterpret_cast<BYTE*>(&w) + 2); };
    auto put32 = [&](DWORD d) { while (t.size() % 4) t.push_back(0); t.insert(t.end(), reinterpret_cast<BYTE*>(&d), reinterpret_cast<BYTE*>(&d) + 4); };
    auto putsz = [&](const wchar_t* s) { do { put16(static_cast<WORD>(*s)); } while (*s++); };
    auto item = [&](DWORD style, int x, int y, int cx, int cy, WORD id, WORD cls, const wchar_t* text) {
        while (t.size() % 4) t.push_back(0);
        put32(style); put32(0);
        put16(static_cast<WORD>(x)); put16(static_cast<WORD>(y));
        put16(static_cast<WORD>(cx)); put16(static_cast<WORD>(cy));
        put16(id);
        put16(0xFFFF); put16(cls);
        if (text) putsz(text); else put16(0x0000);
        put16(0);
    };
    put32(DS_SETFONT | DS_MODALFRAME | DS_CENTER | WS_POPUP | WS_CAPTION | WS_SYSMENU);
    put32(0);
    put16(4);
    put16(0); put16(0); put16(280); put16(122);
    put16(0); put16(0);
    putsz(title);
    put16(8); putsz(L"MS Shell Dlg");
    item(SS_LEFT | WS_GROUP, 8, 8, 264, 18, 1002, 0x0082, label);
    // Bewusst ohne ES_WANTRETURN: Enter soll „OK“ auslösen. Eingefügter
    // mehrzeiliger Text behält seine Zeilenumbrüche trotzdem.
    item(ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL | WS_BORDER | WS_TABSTOP,
         8, 30, 264, 62, 1001, 0x0081, nullptr);
    item(BS_DEFPUSHBUTTON | WS_TABSTOP, 160, 100, 50, 14, IDOK, 0x0080, L"OK");
    item(BS_PUSHBUTTON | WS_TABSTOP, 218, 100, 54, 14, IDCANCEL, 0x0080, L"Abbrechen");

    TextPromptState st{ initial, false };
    const INT_PTR res = DialogBoxIndirectParamW(GetModuleHandleW(nullptr),
        reinterpret_cast<const DLGTEMPLATE*>(t.data()), owner, text_prompt_proc,
        reinterpret_cast<LPARAM>(&st));
    if (res == IDOK && st.ok) { out = st.value; return true; }
    return false;
}

// Vorwärtsdeklarationen (Definitionen weiter unten)
void apply_map_atmosphere_editor();
void rebuild_map_menu();
void open_map_props();
void open_map_new(const std::string& parent_file = "");   // B3: leer = oberste Ebene, sonst Unterkarte
void delete_current_map();
void delete_map_selection();                  // B3: mehrere Zeilen löschen
void maptree_select_all();                    // B3: alle Zeilen auswählen
void maptree_new_group(int nach_zeile);       // B3: Gruppe (Ordner) anlegen
bool apply_props_from_dlg();
bool apply_new_from_dlg();
void push_undo();
void push_undo(const std::string& label);
void push_undo_text(std::string text);
void push_undo_text(const std::string& label, std::string text);
void undo_history_refresh();          // B9: Verlaufs-Fenster nachziehen
void open_undo_history_dialog();      // B9
void open_help_dialog(int page);      // B9: 0 = Bedienung, 1 = Tastenkürzel, 2 = Dialoge
void open_help_context(int index);    // B9: Hilfe zum Fenster, das vorne ist
int  help_context_for_window(HWND window);   // B9: -1 = allgemeiner Text
bool help_context_handle_f1(const MSG& msg); // B9: F1 in modalen Schleifen
void open_colors_dialog();            // B9: Farben der 3D-Marker
void open_first_run_dialog();         // B9: geführter Erststart
void first_run_auto_open();           // B9: beim Start, wenn noch etwas offen ist
void first_run_refresh();             // B9: Häkchen nachziehen
void undo_action();
void redo_action();
void edit_cut_marker();    // B2: Bearbeiten-Menü (Definition bei den Marker-Aktionen)
void edit_copy_marker();
void edit_paste_marker();
void edit_delete_marker();
void edit_menu_update();
void restore_map_snapshot(const std::string& text);
void update_title();
void update_error_indicator();
void sync_object_list();
void sync_marker_list();
void sync_property_fields();
void toolbar_sync_layer();
void toolbar_sync_tool();
int active_editor_tool();   // B9: Werkzeugnummer für die Einstellungen
void toolbar_sync_shape();  // B2: Zeichenform (Stift/Rechteck/Ellipse)
void map_tree_set_dpi(unsigned dpi);
void object_list_set_dpi(unsigned dpi);
void marker_list_set_dpi(unsigned dpi);
bool object_form_pending();
bool apply_property_fields(bool refresh_list = true);
bool resolve_object_edits(bool refresh_list = true);
bool prepare_map_departure();

// Etappe 18b: Projekt-Auswahl im Editor (bisher fix auf "dorf").
bool switch_project(const std::string& name, bool departure_checked = false);
void open_project_dialog();
void scan_maps();
void rebuild_map_menu();
void status_mode(const wchar_t* text);

// Etappe 18k: Kartenbaum (XP-Kartenliste). Item-LPARAM = Karten-Index.
void maptree_fill();
void maptree_sync_from_doc();                 // B3: Karten-Sicht aus dem Dokument
void maptree_apply_selection();               // B3: Mehrfachauswahl zeichnen
int maptree_row_at(HTREEITEM item);           // B3: Zeilenindex eines Knotens
void maptree_select_current();
void maptree_select_index(int index);
bool maptree_indent(int delta);
bool maptree_move_rows(int ziel, bool als_kind);        // B3: Drag&Drop-Umhängen (Zeilen)
bool maptree_move_card(int card, int ziel_card, bool als_kind);   // B3: eine Karte umhängen
void maptree_drag_drop(int von);                        // B3: modale Zieh-Schleife
void maptree_set_start(int index);                      // B3: Karte als Startkarte
void maptree_paste();                                   // B3: kopierte Karte als Geschwister einfügen
bool map_tree_save();
int maptree_selected();
int maptree_selected_row();                   // B3: gewaehlte Zeile (auch Gruppen)
void maptree_update_buttons();

// Etappe 18c: Tileset-Editor.
void open_tileset_dialog();

// Etappe 18d: Splat-Boden (Boden-Flächen pro Karte).
void regen_terrain();
bool splat_edit(float cx, float cz, float sw, float sh,
               const std::string& tex, bool erase, bool snap);   // Etappe 18e
// Etappe 18l: Berge/Senken malen (Höhen-Pinsel im Karten-JSON).
float height_step();
int  height_edit(float cx, float cz, bool sink, bool snap);

// Etappe 17d: Event-Editor (eigenes modusloses Fenster).
void open_event_editor();
void open_event_at(int index);
void close_event_editor();
bool event_editor_open();
void ev_new_event();   // Etappe 33: Doppelklick auf freien Boden im Modus Events
// B4: Rechtsklick-Kontextmenü für Event-/NPC-Marker (Definition bei den Event-Funktionen).
void show_marker_context(HWND h, POINT screen, const MapMarker* marker, bool ground, const math::Vec3& hit);
bool event_editor_focused();
bool event_editor_pending();
bool resolve_event_edits();
bool resolve_event_editor();
void ev_refresh();

// Etappe 19n: Platzier-Dialog für NPCs, Schilder und Objekte.
void open_placement_dialog(int npc_index = -1);

// RGSS-/Ruby-Projektscripts gehören zum geöffneten Projekt.
void open_script_editor();
bool script_editor_focused();
bool script_request_close();
void refresh_project_start_marker();

// Etappe 17f: Grafik-Import + Materialbase.
void open_import_texture();
void refresh_prefab_list();
void open_material_dialog();
void close_material_dialog();
bool material_editor_focused();

// Etappe 17g: Datenbank-Dialog (Helden/Items/Gold).
void open_database_dialog();
void open_event_command_picker();   // Etappe 44: XP-Befehlsauswahl (drei Tabs)
void open_event_command_settings(int type, const EventCommandForm& initial, bool is_update);  // Etappe 45
bool database_editor_open();
bool database_editor_focused();
bool database_request_close();

// Etappe 17h: Sound-Test + Playtest.
void open_soundtest_dialog();
bool soundtest_focused();
void start_playtest();
void open_playtest_options();   // B8: Optionen-Dialog (Umschalt+F4)
// Etappe 49: Playtest-Wächter - Editor gesperrt, solange Rune3D.exe läuft.
bool playtest_running();
void playtest_stop();

// Etappe 17h: Werkzeugleiste mit prozeduralen Icons (kein Ressourcen-File).
void create_toolbar(HWND parent);
int  toolbar_height();

// ------------------------------------------------------------
//  Hilfsfunktionen: UTF-8 <-> UTF-16, Dateien
// ------------------------------------------------------------
std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(static_cast<size_t>(n) > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    return w;
}

std::string wide_to_utf8(const std::wstring& w) {
    if (w.empty()) return std::string();
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n) > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr);
    return s;
}

// Ein Editfeld vollständig auslesen; feste 64-/128-Zeichen-Puffer würden
// lange bestehende Daten beim Übernehmen still abschneiden.
std::string control_text(HWND control) {
    if (!control) return {};
    const int length = GetWindowTextLengthW(control);
    std::wstring text(static_cast<size_t>(std::max(0, length)) + 1, L'\0');
    const int copied = GetWindowTextW(control, text.data(), static_cast<int>(text.size()));
    text.resize(static_cast<size_t>(std::max(0, copied)));
    return wide_to_utf8(text);
}

// B9: Tooltips. Liegt früh, weil die Fenster weiter unten sie beim Aufbau
// an ihre Controls hängen (tooltip_catalog.h steht auf Dateiebene).
#include "editor/tooltip_win.h"

// Für Objekt-Eingaben zusätzlich ungültige UTF-16-Surrogate ablehnen statt
// sie beim Konvertieren unbemerkt durch ein Ersatzzeichen zu verändern.
bool control_text_strict(HWND control, std::string& result) {
    if (!control) return false;
    const int length = GetWindowTextLengthW(control);
    if (length < 0 || length == INT_MAX) return false;
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    const int copied = GetWindowTextW(control, text.data(), length + 1);
    if (copied != length) return false;
    if (copied == 0) { result.clear(); return true; }
    const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), copied,
                                          nullptr, 0, nullptr, nullptr);
    if (bytes <= 0) return false;
    std::string out(static_cast<size_t>(bytes), '\0');
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), copied,
                            out.data(), bytes, nullptr, nullptr) != bytes) return false;
    result = std::move(out);
    return true;
}

// Projekt-/Kartennamen und Engine-Wurzel sind intern UTF-8. Vor jedem
// Windows-Dateizugriff wird strikt zu UTF-16 konvertiert.
bool file_path_to_wide(const std::string& path, std::wstring& out) {
    return core::win_path::to_wide(path, out);
}

bool read_file(const std::string& path, std::string& out) {
    return core::win_path::read_file(path, out);
}

bool file_path_exists(const std::string& path) {
    std::wstring wide_path;
    return file_path_to_wide(path, wide_path) &&
           GetFileAttributesW(wide_path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

// Die Transaktion nennt ihre eigenen, eventuell erhaltenen Dateinamen. Ein
// Backup darf nicht still verschwinden, wenn ein fremder Neuanleger die
// Rücksetzung des ursprünglichen Namens verhindert hat.
void document_result_notice(HWND owner, const wchar_t* title, assets::Result result,
                            const DocumentRecovery& recovery, const std::string& directory) {
    if (result == assets::Result::Ok && recovery.backup.empty() && recovery.temp.empty()) return;
    std::wstring message;
    if (result == assets::Result::Ok) {
        message = L"Der Vorgang wurde abgeschlossen, aber eine Sicherungsdatei blieb erhalten.";
    } else if (result == assets::Result::Conflict) {
        message = L"Die Datei wurde nach der Prüfung erneut geändert, entfernt oder neu angelegt. "
                  L"Es wurde keine fremde Datei überschrieben oder gelöscht. Bitte erneut prüfen.";
    } else if (result == assets::Result::Missing) {
        message = L"Die Datei oder ein benötigter Projektordner fehlt. Der Vorgang wurde abgebrochen.";
    } else if (result == assets::Result::Reparse) {
        message = L"Die Datei oder ein Projektordner ist ein Reparsepunkt (z. B. eine Junction). "
                  L"Dieser Zugriff wird zum Schutz der Daten abgebrochen.";
    } else if (result == assets::Result::Invalid) {
        message = L"Ungültiger Pfad oder Dateityp; Hardlinks sind für diese Aktion nicht erlaubt. "
                  L"Der Vorgang wurde abgebrochen.";
    } else if (result == assets::Result::TooLarge) {
        message = L"Für den vollständigen Dateivergleich steht nicht genügend Speicher zur Verfügung. "
                  L"Der Vorgang wurde abgebrochen.";
    } else {
        message = L"Der Dateizugriff ist gesperrt, fehlgeschlagen oder wird vom Dateisystem nicht unterstützt. "
                  L"Der Vorgang wurde abgebrochen.";
    }
    std::wstring wide_directory;
    const bool has_directory = file_path_to_wide(directory, wide_directory);
    const auto append_path = [&](const wchar_t* label, const std::wstring& name) {
        if (name.empty()) return;
        message += label;
        if (has_directory) message += wide_directory + L"\\";
        message += name;
        std::string utf8;
        if (assets::to_utf8(has_directory ? wide_directory + L"\\" + name : name, utf8))
            core::log_warn("Dokument-Wiederherstellungsdatei: " + utf8);
    };
    append_path(L"\r\n\r\nAlte Datei als Sicherung (bitte prüfen und ggf. wiederherstellen):\r\n", recovery.backup);
    append_path(L"\r\n\r\nNicht entfernte temporäre Datei:\r\n", recovery.temp);
    if (result != assets::Result::Ok)
        core::log_error(std::string("Dokument-Dateiaktion: ") + assets::result_text(result));
    data_prompt(owner, message.c_str(), title,
                MB_OK | (result == assets::Result::Ok ? MB_ICONWARNING : MB_ICONERROR));
}

// Z8: Projektdateien (create_project) und Merker atomar schreiben - Temp-Datei
// neben dem Ziel, fsync, dann MoveFileEx. Ein Fehler beim Schreiben lässt die
// alte Datei unverkürzt stehen; dieselbe Regel wie beim Karten-DocumentStore.
bool write_file(const std::string& path, const std::string& data) {
    std::wstring wide;
    if (!file_path_to_wide(path, wide)) return false;
    return editor_write_file_atomic(wide, data);
}

// ------------------------------------------------- B1/B9: Benutzereinstellungen
// Die Aufteilung ist eine Benutzer-, keine Projekteigenschaft: die Datei liegt
// in der Engine-Wurzel neben dem Editor. Lesen ist tolerant (kaputte Datei =
// Standard), Schreiben atomar - ein Absturz hinterlässt keine halbe Datei.
std::string settings_path() {
    return g.root + "\\" + rune::editor::editor_settings_filename();
}

void settings_load() {
    std::string text;
    if (read_file(settings_path(), text)) {
        g.settings = rune::editor::editor_settings_parse(text);
    } else {
        g.settings = rune::editor::editor_settings_defaults();
    }
    g.wanted_map_height = g.settings.map_height;
    g.scale_index = g.settings.scale;
    g.brush_shape = static_cast<BrushShape>(g.settings.shape);
    g.grid = static_cast<float>(g.settings.grid_step);
    core::log_info("Einstellungen: " + settings_path() +
                   (g.settings.window_placed ? " (Fensterplatz gemerkt)" : " (Standard)"));
}

// Fensterplatz und Aufteilung aus dem laufenden Fenster holen. GetWindowPlacement
// liefert auch bei maximiertem Fenster die normale Größe - sonst würde nach
// einem Neustart nur noch der Vollbildplatz gespeichert.
void settings_capture() {
    g.settings.map_height = g.wanted_map_height;
    // Vor dem ersten set_mode steht noch kein Werkzeug fest (der Projektwechsel
    // beim Start speichert schon). Sonst würde der gemerkte Modus verloren.
    if (g.tool_ready) {
        g.settings.layer = static_cast<int>(g.layer);
        g.settings.tool = active_editor_tool();
    }
    g.settings.scale = g.scale_index;
    g.settings.shape = static_cast<int>(g.brush_shape);
    g.settings.grid_step = static_cast<double>(g.grid);
    // Ein Fenster, das nie gezeigt wurde (Startfehler), darf den gemerkten
    // Platz nicht mit der Windows-Standardposition überschreiben.
    if (!g.main || !IsWindowVisible(g.main)) return;
    WINDOWPLACEMENT wp{};
    wp.length = sizeof(wp);
    if (!GetWindowPlacement(g.main, &wp)) return;
    const RECT& r = wp.rcNormalPosition;
    g.settings.maximized = (wp.showCmd == SW_SHOWMAXIMIZED);
    g.settings.window_x = static_cast<int>(r.left);
    g.settings.window_y = static_cast<int>(r.top);
    g.settings.window_w = static_cast<int>(r.right - r.left);
    g.settings.window_h = static_cast<int>(r.bottom - r.top);
    g.settings.window_placed =
        g.settings.window_w >= rune::editor::EDITOR_WINDOW_MIN_W &&
        g.settings.window_h >= rune::editor::EDITOR_WINDOW_MIN_H;
}

void settings_save() {
    settings_capture();
    if (!write_file(settings_path(), rune::editor::editor_settings_serialize(g.settings)))
        core::log_error("Einstellungen konnten nicht gespeichert werden: " + settings_path());
}

// Gespeicherten Fensterplatz anwenden, aber nur wenn er auf diesem Bildschirm
// noch benutzbar ist (abgesteckter Zweitmonitor darf nicht zum unsichtbaren
// Fenster führen).
void settings_apply_window() {
    if (!g.main) return;
    const int screen_w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int screen_h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (!rune::editor::editor_settings_window_usable(g.settings, screen_w, screen_h)) return;
    SetWindowPos(g.main, nullptr, g.settings.window_x, g.settings.window_y,
                 g.settings.window_w, g.settings.window_h, SWP_NOZORDER | SWP_NOACTIVATE);
    if (g.settings.maximized) ShowWindow(g.main, SW_SHOWMAXIMIZED);
}

// Häkchen im Ansicht-Menü folgt dem Zustand (auch nach "Aufteilung zurücksetzen").
void settings_sync_inspector_menu() {
    if (!g.menu) return;
    CheckMenuItem(g.menu, ID_MENU_INSPECTOR,
                  MF_BYCOMMAND | (g.settings.inspector_visible ? MF_CHECKED : MF_UNCHECKED));
}

void sync_top_down_menu() {
    if (!g.menu) return;
    CheckMenuItem(g.menu, ID_MENU_TOP_DOWN,
                  MF_BYCOMMAND | (g.cam_top_down ? MF_CHECKED : MF_UNCHECKED));
}

// B9: Projekt in den Verlauf holen und sofort sichern - ein Absturz soll den
// letzten Stand nicht verlieren.
void settings_note_project(const std::string& name) {
    if (name.empty()) return;
    rune::editor::editor_settings_note_project(g.settings, "projekte\\" + name);
    settings_save();
}

// Editor bevorzugt die Installation neben bzw. über seiner EXE.
std::string find_root() {
    std::string root;
    core::win_path::find_engine_root(false, root);
    return root;
}

// ------------------------------------------------------------
//  Prefabs aus game/data/prefabs.json (eine Quelle mit dem Spiel)
// ------------------------------------------------------------
void load_prefabs() {
    g.prefabs.clear();
    std::string text;
    if (!read_file(g.root + "\\game\\data\\prefabs.json", text)) {
        core::log_error("prefabs.json nicht gefunden");
        return;
    }
    JsonValue j = json_parse(text);
    const JsonValue* list = j.find("prefabs");
    if (!list || !list->is_arr()) {
        core::log_error("prefabs.json: 'prefabs' fehlt");
        return;
    }
    for (const JsonValue& p : list->arr) {
        Prefab pre;
        if (const JsonValue* id = p.find("id")) pre.id = id->str;
        if (const JsonValue* nm = p.find("name")) pre.name = nm->str;
        if (const JsonValue* parts = p.find("parts")) {
            for (const JsonValue& q : parts->arr) {
                PrefabPart part;
                if (const JsonValue* d = q.find("d")) {
                    part.d.x = static_cast<float>(d->arr.size() > 0 ? d->arr[0].number() : 0);
                    part.d.y = static_cast<float>(d->arr.size() > 1 ? d->arr[1].number() : 0);
                    part.d.z = static_cast<float>(d->arr.size() > 2 ? d->arr[2].number() : 0);
                }
                if (const JsonValue* s = q.find("s")) {
                    part.s.x = static_cast<float>(s->arr.size() > 0 ? s->arr[0].number() : 1);
                    part.s.y = static_cast<float>(s->arr.size() > 1 ? s->arr[1].number() : 1);
                    part.s.z = static_cast<float>(s->arr.size() > 2 ? s->arr[2].number() : 1);
                }
                if (const JsonValue* c = q.find("c")) part.c = static_cast<uint32_t>(c->number());
                if (const JsonValue* t = q.find("tex")) {
                    part.tex = t->str;
                    if (std::find(g.tex_names.begin(), g.tex_names.end(), t->str) ==
                        g.tex_names.end()) {
                        g.tex_names.push_back(t->str);
                    }
                }
                if (const JsonValue* ti = q.find("tile")) part.tile = static_cast<float>(ti->number());
                pre.parts.push_back(part);
                // Bodenradius: grösste horizontale Ausdehnung (wie Prefabs.radius_of)
                const float ext = std::sqrt(part.d.x * part.d.x + part.d.z * part.d.z) +
                                  std::max(part.s.x, part.s.z) * 0.5f;
                pre.radius = std::max(pre.radius, ext);
            }
        }
        g.prefabs.push_back(std::move(pre));
    }
    char buf[64];
    std::snprintf(buf, sizeof(buf), "Prefabs geladen: %d", static_cast<int>(g.prefabs.size()));
    core::log_info(buf);
}

// Etappe 37: Palette nach einem neuen Objekt-Typ auffrischen, ohne die
// bestehende Auswahl zu verlieren.
void refresh_prefab_list() {
    if (!g.list_prefab) return;
    SendMessageW(g.list_prefab, LB_RESETCONTENT, 0, 0);
    for (const Prefab& p : g.prefabs) {
        const std::wstring label = utf8_to_wide(p.name);
        SendMessageW(g.list_prefab, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
    }
    if (!g.prefabs.empty()) {
        g.sel_prefab = std::clamp(g.sel_prefab, 0, static_cast<int>(g.prefabs.size()) - 1);
        SendMessageW(g.list_prefab, LB_SETCURSEL, static_cast<WPARAM>(g.sel_prefab), 0);
    }
}

// ------------------------------------------------------------
//  Etappe 17f: Grafik-Import + Materialbase
//
//  PNG/BMP werden per Windows Imaging Component (WIC) dekodiert und als rohe
//  RGBA-Datei unter projekte/<p>/data/textures/<name>.rgba gespeichert; die
//  Metadaten stehen in data/textures.json. Das Spiel liest beides in
//  Textures.register_project (Ruby braucht keinen Bilddecoder).
// ------------------------------------------------------------
static std::vector<MaterialInfo> g_materials;

// Beliebige Bilddatei (PNG/BMP/JPG) -> 8-Bit-RGBA, Zeilen von oben nach unten.
// Auch die komprimierte Eingabe ist begrenzt. WIC sieht die stabil gelesenen
// Bytes, und die Bilddimensionen werden vor Konverter und Pixelallokation geprüft.
bool decode_image_wic(const std::string& path, int& out_w, int& out_h,
                      std::vector<uint8_t>& out_rgba) {
    out_w = out_h = 0;
    out_rgba.clear();
    IWICImagingFactory* factory = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* conv = nullptr;
    std::string source; // bleibt bis nach dem Freigeben des WIC-Streams gültig
    bool ok = false;
    try {
        std::wstring wpath;
        if (assets::to_wide(path, wpath)) {
            assets::Handle input(CreateFileW(wpath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                             OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
            if (input.valid() && assets::read_locked(input.get(), world::TEXTURE_MAX_SOURCE_BYTES, source) == assets::Result::Ok &&
                !source.empty()) {
                HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                              IID_PPV_ARGS(&factory));
                if (SUCCEEDED(hr)) hr = factory->CreateStream(&stream);
                if (SUCCEEDED(hr)) hr = stream->InitializeFromMemory(
                    reinterpret_cast<BYTE*>(source.data()), static_cast<DWORD>(source.size()));
                if (SUCCEEDED(hr)) hr = factory->CreateDecoderFromStream(
                    stream, nullptr, WICDecodeMetadataCacheOnDemand, &decoder);
                if (SUCCEEDED(hr)) hr = decoder->GetFrame(0, &frame);
                UINT w = 0, h = 0;
                if (SUCCEEDED(hr)) hr = frame->GetSize(&w, &h);
                std::size_t bytes = 0;
                if (SUCCEEDED(hr) && w <= static_cast<UINT>(world::TEXTURE_MAX_DIMENSION) &&
                    h <= static_cast<UINT>(world::TEXTURE_MAX_DIMENSION) &&
                    world::texture_byte_count(static_cast<int>(w), static_cast<int>(h), bytes)) {
                    hr = factory->CreateFormatConverter(&conv);
                    if (SUCCEEDED(hr)) hr = conv->Initialize(frame, GUID_WICPixelFormat32bppRGBA,
                        WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
                    if (SUCCEEDED(hr)) {
                        std::vector<uint8_t> pixels(bytes);
                        hr = conv->CopyPixels(nullptr, w * 4, static_cast<UINT>(pixels.size()), pixels.data());
                        if (SUCCEEDED(hr)) {
                            out_w = static_cast<int>(w);
                            out_h = static_cast<int>(h);
                            out_rgba = std::move(pixels);
                            ok = true;
                        }
                    }
                }
            }
        }
    } catch (const std::bad_alloc&) {
        core::log_error("Import: nicht genügend Speicher für das Bild");
    } catch (const std::length_error&) {
        core::log_error("Import: Bild überschreitet den Speicherbereich");
    }
    if (conv) conv->Release();
    if (frame) frame->Release();
    if (decoder) decoder->Release();
    if (stream) stream->Release();
    if (factory) factory->Release();
    return ok;
}

// Der vollständige Baum und die Originalbytes bleiben bis zu einem
// erfolgreichen, konfliktgeprüften Commit erhalten.
static JsonValue g_material_document;
static bool g_material_writable = false;
static bool g_material_disk_present = false;
static std::string g_material_disk_text;
static std::string g_material_error;
// Die beim Laden geprüften Ordnerhandles bleiben bis zum Projektwechsel offen.
// So kann ein zwischen Lesen und Speichern ausgetauschtes Projektverzeichnis
// nicht trotz identischer Manifestbytes als anderes Ziel akzeptiert werden.
static std::unique_ptr<assets::ProjectStore> g_material_store;
static std::uint64_t g_material_store_epoch = 0;
// Nur der kopflose Import erhält seinen Projektnamen direkt aus der UTF-16-CLI.
static std::wstring g_material_cli_project;

assets::Result mat_open_store(assets::ProjectStore& store) {
    std::wstring project = g_material_cli_project;
    if (project.empty() && !assets::to_wide(g.project_name, project)) return assets::Result::Invalid;
    if (!assets::component(project)) return assets::Result::Invalid;
    return store.open(g.root, &project);
}

void mat_error(const std::string& message) {
    g_material_error = message;
    core::log_warn("Material: " + message);
}

const char* mat_parse_problem(MaterialParse status) {
    switch (status) {
        case MaterialParse::InvalidJson: return "ungültiges JSON";
        case MaterialParse::InvalidRoot: return "textures ist keine Liste";
        case MaterialParse::InvalidUtf8: return "ungültiges UTF-8";
        case MaterialParse::Duplicate: return "doppelte Schlüssel oder Materialnamen";
        case MaterialParse::Nonfinite: return "nicht darstellbare Kommazahl";
        case MaterialParse::TooLarge: return "Datei oder Materialliste zu gross";
        case MaterialParse::TooDeep: return "JSON zu tief verschachtelt";
        case MaterialParse::Ok: return "";
    }
    return "unbekannter Fehler";
}

void mat_register(assets::ProjectStore& store, const MaterialInfo& m) {
    if (!g.renderer) return;
    std::size_t need = 0;
    if (!world::texture_byte_count(m.w, m.h, need)) return;
    std::string bytes;
    const assets::Result result = store.read_texture(m.file, need, bytes);
    if (result != assets::Result::Ok) {
        core::log_warn("Textur '" + m.name + "' nicht sicher lesbar: " + assets::result_text(result));
        return;
    }
    if (g.renderer->add_texture(m.name, m.w, m.h, reinterpret_cast<const uint8_t*>(bytes.data())) < 0)
        core::log_warn("Textur '" + m.name + "' konnte nicht im Renderer angemeldet werden");
}

// Fehlende Datei ist ein leerer NEUER Katalog; eine unlesbare oder defekte
// vorhandene Datei ist dagegen schreibgeschützt und wird nie ersetzt.
void mat_load() {
    g_material_store.reset();
    g_materials.clear();
    g_material_document = JsonValue{};
    g_material_writable = false;
    g_material_disk_present = false;
    g_material_disk_text.clear();
    g_material_error.clear();
    try {
        auto store = std::make_unique<assets::ProjectStore>();
        assets::Result result = mat_open_store(*store);
        if (result != assets::Result::Ok) {
            mat_error(std::string("Projektpfad nicht sicher: ") + assets::result_text(result));
            return;
        }
        std::string text;
        result = store->read_manifest(text);
        if (result == assets::Result::Missing) {
            g_material_document = JsonValue::make_obj();
            g_material_document.set("textures", JsonValue::make_arr());
            g_material_store_epoch = g.project_epoch;
            g_material_store = std::move(store);
            g_material_writable = true;
            return;
        }
        if (result != assets::Result::Ok) {
            mat_error(std::string("textures.json nicht sicher lesbar: ") + assets::result_text(result));
            return;
        }
        JsonValue parsed;
        const MaterialParse status = material_parse(text, parsed);
        if (status != MaterialParse::Ok) {
            mat_error(std::string("textures.json bleibt unverändert: ") + mat_parse_problem(status));
            return;
        }
        g_material_document = std::move(parsed);
        g_material_disk_present = true;
        g_material_disk_text = std::move(text);
        g_materials = material_entries(g_material_document);
        const JsonValue* list = material_array(g_material_document);
        if (list && list->arr.size() != g_materials.size())
            core::log_warn("Material: ungültige Einträge bleiben im Dokument erhalten und werden nicht geladen");
        for (const MaterialInfo& m : g_materials) mat_register(*store, m);
        core::log_info("Materialien geladen: " + std::to_string(g_materials.size()));
        g_material_store_epoch = g.project_epoch;
        g_material_store = std::move(store);
        g_material_writable = true;
    } catch (const std::bad_alloc&) {
        g_material_writable = false;
        mat_error("nicht genügend Speicher beim Laden");
    } catch (const std::length_error&) {
        g_material_writable = false;
        mat_error("Materialdatei überschreitet den Speicherbereich");
    }
}

bool mat_commit_with_store(assets::ProjectStore& store, JsonValue candidate) {
    if (!g_material_writable) {
        mat_error("Materialdatei ist schreibgeschützt; Projekt erneut öffnen und extern prüfen");
        return false;
    }
    std::string output = json_write(candidate);
    // Vor dem Commit alles Allokierende vorbereiten. Nach dem Dateitausch
    // dürfen weder ein OOM noch ein Rückbau die referenzierte RGBA entfernen.
    std::vector<MaterialInfo> prepared = material_entries(candidate);
    if (output.size() > world::TEXTURE_MAX_MANIFEST_BYTES) {
        mat_error("textures.json würde die Grössengrenze überschreiten");
        return false;
    }
    std::wstring recovery;
    const assets::Result result = store.save_manifest(g_material_disk_present, g_material_disk_text, output, recovery);
    if (result != assets::Result::Ok) {
        if (result == assets::Result::Conflict) g_material_writable = false;
        std::string message = std::string("nicht gespeichert: ") + assets::result_text(result);
        std::string recovery_utf8;
        if (!recovery.empty() && assets::to_utf8(recovery, recovery_utf8))
            message += "; Sicherung unter data\\" + recovery_utf8 + " erhalten";
        mat_error(message);
        return false;
    }
    g_material_document = std::move(candidate);
    g_material_disk_text = std::move(output);
    g_material_disk_present = true;
    g_materials = std::move(prepared);
    g_material_error.clear();
    if (!recovery.empty()) {
        try {
            std::string recovery_utf8;
            if (assets::to_utf8(recovery, recovery_utf8))
                core::log_warn("Material: Sicherung konnte nicht entfernt werden: data\\" + recovery_utf8);
        } catch (...) {} // erfolgreiche Änderung darf nicht nachträglich scheitern
    }
    return true;
}

bool mat_commit(JsonValue candidate) {
    try {
        if (!g_material_store || g_material_store_epoch != g.project_epoch) {
            mat_error("Projektverzeichnis nicht mehr gebunden; Projekt erneut öffnen");
            return false;
        }
        return mat_commit_with_store(*g_material_store, std::move(candidate));
    } catch (const std::bad_alloc&) {
        mat_error("nicht genügend Speicher; keine Änderung übernommen");
    } catch (const std::length_error&) {
        mat_error("Materialdaten überschreiten den Speicherbereich");
    }
    return false;
}

// Ein OOM zwischen Dateianlage und Katalog-Commit darf keine eigene
// unreferenzierte Datei still zurücklassen; niemals fremde Pfade löschen.
struct MatNewFileGuard {
    assets::Handle& file;
    const std::string& name;
    bool committed = false;
    ~MatNewFileGuard() {
        if (!committed && file.valid() && !assets::delete_owned_handle(file.get())) {
            try { core::log_warn("Material: unbenutzte neue Datei erhalten: textures\\" + name); }
            catch (...) {}
        }
    }
};

// Eine neue RGBA-Datei wird exklusiv angelegt und bleibt gesperrt, bis der
// Katalog erfolgreich gespeichert ist. Beim Fehlschlag nur das eigene Handle
// löschen; niemals einen fremden Pfad überschreiben oder löschen.
bool mat_store_texture(MaterialInfo material, const std::string& data, bool replace) {
    try {
        if (!g_material_writable) {
            if (g_material_error.empty()) mat_error("textures.json ist schreibgeschützt");
            return false;
        }
        g_material_error.clear();
        std::size_t count = 0;
        if (!material_name_valid(material.name) || !texture_file_is_flat(material.file) ||
            !world::texture_byte_count(material.w, material.h, count) || count != data.size()) {
            mat_error("Texturname, Dateiname oder Bildgrösse ungültig");
            return false;
        }
        const JsonValue* list = material_array(g_material_document);
        if (!list) { mat_error("Materialliste nicht verfügbar"); return false; }
        for (const JsonValue& entry : list->arr) {
            const JsonValue* name = entry.is_obj() ? entry.find("name") : nullptr;
            if (name && name->is_str() && name->str == material.name && !replace) {
                mat_error("Materialname bereits vorhanden; bestehende Daten bleiben erhalten");
                return false;
            }
        }
        if (!g_material_store || g_material_store_epoch != g.project_epoch) {
            mat_error("Projektverzeichnis nicht mehr gebunden; Projekt erneut öffnen");
            return false;
        }
        assets::ProjectStore& store = *g_material_store;
        assets::Handle created;
        std::string actual;
        assets::Result r = store.create_texture(material.file, data, actual, created);
        if (r != assets::Result::Ok) {
            mat_error(std::string("RGBA-Datei nicht angelegt: ") + assets::result_text(r));
            return false;
        }
        MatNewFileGuard guard{created, actual};
        material.file = actual;
        JsonValue candidate = g_material_document;
        if (!material_upsert(candidate, material) || !mat_commit_with_store(store, std::move(candidate))) {
            if (g_material_error.empty()) mat_error("ungültiger Alteintrag wurde nicht ersetzt");
            return false;
        }
        guard.committed = true;
        created.reset();
        try {
            if (g.renderer && g.renderer->add_texture(material.name, material.w, material.h,
                    reinterpret_cast<const uint8_t*>(data.data())) < 0)
                core::log_warn("Material gespeichert, aber im Renderer nicht angemeldet: " + material.name);
        } catch (...) {} // der Dateicommit ist bereits erfolgreich
        return true;
    } catch (const std::bad_alloc&) {
        mat_error("nicht genügend Speicher beim Import");
    } catch (const std::length_error&) {
        mat_error("Textur überschreitet den Speicherbereich");
    }
    return false;
}

// Dateiname -> eindeutiger Materialname (klein, nur a-z/0-9/_).
std::string mat_slug(std::string base) {
    const size_t slash = base.find_last_of("\\/");
    if (slash != std::string::npos) base = base.substr(slash + 1);
    const size_t dot = base.find_last_of('.');
    if (dot != std::string::npos) base = base.substr(0, dot);
    std::string cleaned;
    for (char c : base) {
        if (cleaned.size() >= 96) break;
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        else if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) c = '_';
        if (c == '_' && (cleaned.empty() || cleaned.back() == '_')) continue;
        cleaned += c;
    }
    if (cleaned.empty()) cleaned = "textur";
    auto used = [&](const std::string& name) {
        const JsonValue* list = material_array(g_material_document);
        if (list) for (const JsonValue& entry : list->arr) {
            const JsonValue* n = entry.is_obj() ? entry.find("name") : nullptr;
            if (n && n->is_str() && n->str == name) return true;
        }
        return g.renderer && g.renderer->texture_index(name) >= 0;
    };
    std::string candidate = cleaned;
    int n = 2;
    while (used(candidate)) candidate = cleaned + "_" + std::to_string(n++);
    return candidate;
}

// Bild importieren: decode, neue Datei und nichtdestruktiven Katalog committen.
bool mat_import_file(const std::string& src, std::string& out_name) {
    if (g.project_dir.empty() || !g_material_writable) {
        if (g_material_error.empty())
            mat_error("kein sicher geöffnetes Projekt oder schreibgeschützte Materialdatei");
        return false;
    }
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
    if (!decode_image_wic(src, w, h, rgba)) {
        mat_error("Bild nicht sicher lesbar, zu gross oder ungültig: " + src);
        return false;
    }
    MaterialInfo m;
    m.name = out_name.empty() ? mat_slug(src) : out_name;
    m.file = m.name + ".rgba";
    m.source = src;
    m.w = w;
    m.h = h;
    m.tile = 2.0;
    m.imported = true;
    const std::string data(reinterpret_cast<const char*>(rgba.data()), rgba.size());
    if (!mat_store_texture(m, data, false)) return false;
    out_name = m.name;
    core::log_info("Textur importiert: " + m.name + " (" + std::to_string(w) + "x" +
                   std::to_string(h) + ") aus " + src);
    if (g.renderer && g.cur_map >= 0) regen_terrain();
    return true;
}

// Verfügbare Materialnamen (Prefab-Texturen + importierte), sortiert.
std::vector<std::string> mat_all_names() {
    std::vector<std::string> names = g.tex_names;
    if (std::find(names.begin(), names.end(), "gras") == names.end()) names.push_back("gras");
    // Auch noch nicht gespeicherte F7-Kacheln gehören zur aktuellen
    // Projekt-Ebene; nach Projektwechsel verschwinden sie automatisch.
    if (g.renderer) for (const std::string& name : g.renderer->texture_names()) {
        if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
    }
    for (const MaterialInfo& m : g_materials) {
        if (std::find(names.begin(), names.end(), m.name) == names.end()) {
            names.push_back(m.name);
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

// Etappe 38: F5 zeigt Materialien mit ihrem Projektordner. Der gespeicherte
// Name bleibt unverändert; nur die Anzeige wird qualifiziert.
std::vector<std::string> mat_all_display() {
    std::vector<std::string> labels;
    for (const std::string& name : mat_all_names()) {
        std::string label = name;
        for (const MaterialInfo& material : g_materials) {
            if (material.name == name) {
                label = material_display_name(material);
                break;
            }
        }
        if (label.empty() ||
            std::find(labels.begin(), labels.end(), label) != labels.end()) continue;
        labels.push_back(label);
    }
    return labels;
}

const MaterialInfo* mat_find(const std::string& name) {
    for (const MaterialInfo& m : g_materials) {
        if (m.name == name) return &m;
    }
    return nullptr;
}

// ------------------------------------------------------------
//  Karten laden/speichern (map_root bleibt komplett erhalten)
// ------------------------------------------------------------
// ============================================================================
//  Etappe 18h: Problem-Backlog — der Editor sammelt selbst gefundene Fehler
//  der Kartendaten (unbekannte Befehle/Trigger, kaputte Seiten, fehlende
//  Materialien) und zeigt sie im Probleme-Dialog (F10) an. Der Scan läuft
//  automatisch nach jedem Kartenladen und per Knopf im Dialog.
// ============================================================================
enum { IDPB_LIST = 5301, IDPB_SCAN = 5302, IDPB_CLOSE = 5303, IDPB_L_COUNT = 5304,
       IDPB_FILTER = 5305, IDPB_REGELN = 5306 };   // B8: „Regeln anzeigen"

// B8: Ort eines Fundes, damit die F10-Liste per Doppelklick zum Auslöser
// springt. -1 = nicht verortet. `event`/`object` sind Indizes in den Karten-
// Arrays, `page`/`command` 0-basiert (command = Oberbefehl der Seite).
struct IssueLocation {
    int event = -1;
    int page = -1;
    int command = -1;
    int object = -1;
};
struct EditorIssue {
    int severity;          // 1 = Warnung, 2 = Fehler
    std::string area;
    std::string text;
    IssueLocation loc;     // B8: Sprungziel (leer = nur Karten-Ebene)
};
static std::vector<EditorIssue> g_issues;
// Der Scan setzt diesen Kontext beim Wandern durch Objekte/Events/Seiten/
// Befehle; issue_report kopiert ihn in jeden Fund. Außerhalb der Schleifen
// ist er leer, damit Karten-Ebene-Funde (Terrain, Begegnungen) kein Ziel haben.
static IssueLocation g_issue_ctx;

static void issue_clear() {
    g_issues.clear();
}

static void issue_report(int severity, const std::string& area, const std::string& text) {
    g_issues.push_back({ severity, area, text, g_issue_ctx });
    core::log_warn("[Backlog] " + area + ": " + text);
}

static bool issue_known_trigger(const std::string& t) {
    return t == "action" || t == "touch" || t == "auto" || t == "parallel";
}

// Bekannte Befehlstypen (eigene Liste, damit der Scan VOR der Event-Editor-
// Sektion stehen kann — EV_TYPES wird erst dort definiert).
// Register (Z8): docs/befehle.json; tools/befehle_test.rb vergleicht diese
// Liste mit CMD_TYPES, EvType/EV_TYPES und interpreter.rb.
const char* const ISSUE_CMD_TYPES[] = {
    "text", "choices", "log",
    "wait", "switch", "toggle_switch", "variable",
    "if_switch", "if_variable", "script",
    "teleport", "move_player", "heal",
    "weather", "effect", "sound",
    "item", "gold",
    "save_game", "load_game",
    "self_switch", "if_self_switch", "fade",
    "move_route", "input_number", "battle",
    "loop", "break", "label", "jump", "exit_event", "erase_event",
    "button_input", "text_options", "common_event",
    "if_gold", "if_item", "if_script", "if_actor", "if_button",
    "save_access", "menu_access", "encounter_access", "timer",
    "actor_hp", "actor_sp", "actor_exp", "actor_level", "party_member", "shop", "name_input", "screen_tone", "flash", "menu", "if_battle_result", "shake",
    "show_picture", "move_picture", "rotate_picture", "tint_picture", "erase_picture",
    "play_bgm", "fadeout_bgm", "play_bgs", "fadeout_bgs",
    "save_bgm", "resume_bgm", "memorize_audio", "restore_audio",
    "state", "actor_param", "actor_name", "actor_skill",
    "conditional_branch", "change_weapons", "change_armors", "change_windowskin", "change_battle_bgm", "change_battle_end_me", "scroll_map", "change_map_settings", "change_fog_color_tone", "change_fog_opacity", "show_animation", "change_transparent_flag", "wait_for_move_completion", "prepare_transition", "stop_se", "change_equipment", "change_actor_class", "change_actor_graphic", "change_enemy_hp", "change_enemy_sp", "change_enemy_state", "enemy_recover_all", "enemy_appearance", "enemy_transform", "show_battle_animation", "deal_damage", "force_action", "abort_battle", "game_over", "return_to_title_screen",
    "set_event_location"
};
const int ISSUE_CMD_TYPE_COUNT =
    static_cast<int>(sizeof(ISSUE_CMD_TYPES) / sizeof(ISSUE_CMD_TYPES[0]));

// Befehlsliste rekursiv prüfen (inkl. Dann-/Sonst-/Choices-Zweige).
static void issues_scan_commands(const JsonValue& list, const std::string& where) {
    if (!list.is_arr()) return;
    // B8: Nur die oberste Ebene setzt das Sprungziel (Oberbefehl); verschachtelte
    // Zweige behalten ihn, damit der Doppelklick den betreffenden Oberbefehl wählt.
    const bool top = g_issue_ctx.command < 0;
    for (int i = 0; i < static_cast<int>(list.arr.size()); ++i) {
        if (top) g_issue_ctx.command = i;
        const JsonValue& c = list.arr[i];
        const std::string w = where + " Befehl #" + std::to_string(i + 1);
        if (!c.is_obj()) { issue_report(2, w, "Befehl ist kein Objekt"); continue; }
        const JsonValue* cmd = c.find("cmd");
        if (!cmd || !cmd->is_str()) { issue_report(2, w, "ohne 'cmd'"); continue; }
        bool known = false;
        for (int t = 0; t < ISSUE_CMD_TYPE_COUNT; ++t) {
            if (cmd->str == ISSUE_CMD_TYPES[t]) known = true;
        }
        if (!known) issue_report(2, w, "unbekannter Befehlstyp '" + cmd->str + "'");
        // Z8: auch if_self_switch hat Zweige (MapCheck prüft sie längst,
        // der Editor-Issue-Scan ließ sie bisher aus).
        if (event_cmd_has_branches(cmd->str)) {
            const JsonValue* th = c.find("then");
            const JsonValue* el = c.find("else");
            if (!th || !th->is_arr()) issue_report(1, w, "'then' fehlt/kein Array");
            if (!el || !el->is_arr()) issue_report(1, w, "'else' fehlt/kein Array");
            if (th && th->is_arr()) issues_scan_commands(*th, w + " (Dann)");
            if (el && el->is_arr()) issues_scan_commands(*el, w + " (Sonst)");
        }
        // Etappe 20c: Schleifenkörper (XP 112/413) rekursiv mitprüfen.
        if (cmd->str == "loop") {
            const JsonValue* body = c.find("commands");
            if (!body || !body->is_arr()) issue_report(1, w, "'commands' fehlt/kein Array");
            else issues_scan_commands(*body, w + " (Schleife)");
        }
        // Self-Switch-Buchstabe A-D (gleiche Regel wie MapCheck#pruefe_befehl);
        // ohne gültigen Buchstaben setzt die Laufzeit den Schalter nicht.
        if (event_cmd_uses_self_switch_letter(cmd->str)) {
            const JsonValue* l = c.find("letter");
            const std::string buchstabe = (l && l->is_str()) ? l->str : std::string();
            if (!event_self_switch_letter_ok(buchstabe))
                issue_report(2, w, "'letter' muss A, B, C oder D sein");
        }
        if (cmd->str == "choices") {
            const JsonValue* opts = c.find("options");
            const JsonValue* br = c.find("branches");
            if (!opts || !opts->is_arr() || opts->arr.empty())
                issue_report(2, w, "'options' fehlt/leer");
            if (!br || !br->is_arr()) {
                issue_report(2, w, "'branches' fehlt");
            } else if (opts && opts->is_arr() && br->arr.size() < opts->arr.size()) {
                issue_report(1, w, "weniger Zweige als Optionen");
            }
            // Z5: cancel-Werte (XP "When Cancel") - dieselben Regeln wie
            // MapCheck#pruefe_befehl (choices-Zweig): aus/verzweigung,
            // Zahl 0-basiert gegen die Optionsliste, auch als Ziffernstring.
            const JsonValue* cx = c.find("cancel");
            if (cx && !cx->is_null() && cx->type != JsonValue::Type::Bool) {
                bool ok_cancel = false;
                if (cx->is_str() && (cx->str == "aus" || cx->str == "verzweigung")) {
                    ok_cancel = true;
                } else {
                    long long nr = 0;
                    bool zahl = false;
                    if (cx->is_num()) {
                        // Nur echte JSON-Ganzzahlen (wie Ruby: 1.0 ist kein Integer).
                        const double d = cx->number();
                        zahl = cx->is_int && d == static_cast<double>(static_cast<long long>(d));
                        nr = static_cast<long long>(d);
                    } else if (cx->is_str() && !cx->str.empty() &&
                               cx->str.find_first_not_of("0123456789") == std::string::npos) {
                        // Nur Ziffern - gegen Überlauf begrenzen (stoll wirft sonst).
                        if (cx->str.size() <= 18) { zahl = true; nr = std::stoll(cx->str); }
                    }
                    ok_cancel = zahl && opts && opts->is_arr() && nr >= 0 &&
                                nr < static_cast<long long>(opts->arr.size());
                }
                if (!ok_cancel)
                    issue_report(1, w, "unbekannter cancel-Wert (aus/verzweigung/Optionsnummer)");
            }
            const JsonValue* cb = c.find("cancel_branch");
            if (cx && ((cx->is_str() && cx->str == "verzweigung") ||
                       (cx->type == JsonValue::Type::Bool && cx->b))) {
                if (!cb || !cb->is_arr()) issue_report(1, w, "'cancel_branch' fehlt/kein Array");
            }
            if (cb && !cb->is_arr()) issue_report(2, w, "'cancel_branch' ist kein Array");
            // Zweige rekursiv prüfen (fehlte bisher auch in MapCheck - Z5).
            if (br && br->is_arr())
                for (size_t bi = 0; bi < br->arr.size(); ++bi)
                    if (br->arr[bi].is_arr())
                        issues_scan_commands(br->arr[bi], w + " (Zweig #" + std::to_string(bi + 1) + ")");
            if (cb && cb->is_arr()) issues_scan_commands(*cb, w + " (Abbruch)");
        }
        if (cmd->str == "text") {
            const JsonValue* lines = c.find("lines");
            if (!lines || !lines->is_arr() || lines->arr.empty())
                issue_report(1, w, "'lines' fehlt/leer");
        }
        // Etappe 19i: Zahleneingabe + Kampf brauchen 'name'.
        if (cmd->str == "input_number" || cmd->str == "battle") {
            const JsonValue* nm = c.find("name");
            if (!nm || !nm->is_str() || nm->str.empty())
                issue_report(2, w, "'name' fehlt oder ist leer");
        }
    }
    if (top) g_issue_ctx.command = -1;
}

// Etappe 19k.3: Liegt (x, z) in einer Block-Zone der aktuellen Karte?
// Gleiche Rechnung wie Passage.zone? (Ruby) und Physics::is_blocked (C++):
// x/z = Mitte, Rand gehört dazu, wirkungslose Zonen (w/h <= 0) zählen nicht.
static bool blocked_zone_at(float x, float z) {
    const JsonValue* bl = g.map_root.find("blocked");
    if (!bl || !bl->is_arr()) return false;
    for (const JsonValue& b : bl->arr) {
        if (!b.is_obj()) continue;
        auto num = [&b](const char* k) {
            const JsonValue* v = b.find(k);
            return v ? static_cast<float>(v->number(0.0)) : 0.0f;
        };
        const float w = num("w"), h = num("h");
        if (w <= 0.0f || h <= 0.0f) continue;
        if (std::fabs(x - num("x")) * 2.0f <= w &&
            std::fabs(z - num("z")) * 2.0f <= h) {
            return true;
        }
    }
    return false;
}

// Die geladene Karte komplett prüfen und den Backlog neu füllen.
void issues_scan_map() {
    issue_clear();
    g_issue_ctx = {};
    if (g.cur_map < 0 || !g.map_root.is_obj()) return;
    const std::string mapname =
        (g.cur_map >= 0 && g.cur_map < static_cast<int>(g.map_files.size()))
            ? g.map_files[g.cur_map] : std::string("?");

    // Objekte: Prefab-Typ + Material-Override
    if (JsonValue* objs = g.map_root.find("objects"); objs && objs->is_arr()) {
        for (int i = 0; i < static_cast<int>(objs->arr.size()); ++i) {
            g_issue_ctx = {}; g_issue_ctx.object = i;   // B8: Sprungziel Objekt
            const JsonValue& o = objs->arr[i];
            const std::string w = mapname + " Objekt #" + std::to_string(i + 1);
            if (!o.is_obj()) { issue_report(2, w, "ist kein Objekt"); continue; }
            if (!object_props_viewable(o))
                issue_report(1, w, "Position/Drehung ungültig, mehrfach oder extrem; keine Vorschau");
            const JsonValue* type = o.find("type");
            if (!type || !type->is_str() || type->str.empty()) {
                issue_report(2, w, "ohne 'type'");
            } else {
                bool known = false;
                for (const Prefab& p : g.prefabs) {
                    if (p.id == type->str) known = true;
                }
                if (!known) issue_report(1, w, "unbekannter Prefab-Typ '" + type->str + "'");
            }
            const JsonValue* tex = o.find("tex");
            if (tex && tex->is_str() && !tex->str.empty()) {
                const std::vector<std::string> names = mat_all_names();
                if (std::find(names.begin(), names.end(), tex->str) == names.end()) {
                    issue_report(1, w, "Material '" + tex->str + "' ist nicht geladen");
                }
            }
        }
    }
    g_issue_ctx = {};

    // Etappe 19k.2: Block-Zonen (Passierbarkeit) - wie MapCheck.pruefe_blocked.
    if (JsonValue* bl = g.map_root.find("blocked"); bl) {
        if (!bl->is_arr()) {
            issue_report(2, mapname + " blocked", "ist keine Liste");
        } else {
            for (int i = 0; i < static_cast<int>(bl->arr.size()); ++i) {
                const JsonValue& b = bl->arr[i];
                const std::string w = mapname + " blocked #" + std::to_string(i + 1);
                if (!b.is_obj()) { issue_report(2, w, "ist kein Objekt"); continue; }
                for (const char* k : { "x", "z", "w", "h" }) {
                    const JsonValue* v = b.find(k);
                    if (!v || !v->is_num()) {
                        issue_report(2, w, std::string("'") + k +
                                           "' fehlt oder ist keine Zahl");
                    } else if ((k[0] == 'w' || k[0] == 'h') && v->number(0.0) <= 0.0) {
                        issue_report(1, w, std::string("'") + k + "' muss > 0 sein");
                    }
                }
            }
        }
    }

    // Etappe 19l: Zufallskämpfe (auch im kopflosen C++-Test geprüft).
    // Die Existenz der Truppen prüft erst Battle.start gegen die Datenbank.
    issue_scan_encounters(g.map_root.find("encounters"), mapname + " encounters", issue_report);
    issue_scan_placement_heights(g.map_root, mapname, issue_report);
    const TerrainPreview terrain = terrain_preview_read(g.map_root);
    if (!terrain.ok())
        issue_report(1, mapname + " terrain", terrain.error + "; keine Gelände-Vorschau");
    else if (g.terrain_memory_error)
        issue_report(1, mapname + " terrain", "Speicher für die Gelände-Vorschau nicht verfügbar; kein Gelände");
    else if (!g.terrain_error.empty())
        issue_report(1, mapname + " terrain", g.terrain_error + "; keine Gelände-Vorschau");
    if (!g.terrain_warning.empty()) issue_report(1, mapname + " terrain", g.terrain_warning);
    for (const std::string& warning : terrain.warnings) issue_report(1, mapname + " terrain", warning);
    const AtmospherePreview atmosphere = atmosphere_preview_read(g.map_root);
    for (const std::string& warning : atmosphere.warnings) issue_report(1, mapname + " Atmosphäre", warning);

    // Etappe 19k.3: Positionen in Block-Zonen (Parität zu MapCheck) - der
    // Spieler käme dort nicht hinein, NPCs stünden an der Wand und Wegpunkte
    // wären unerreichbar.
    if (const JsonValue* bl2 = g.map_root.find("blocked");
        bl2 && bl2->is_arr() && !bl2->arr.empty()) {
        auto punkt = [](const JsonValue& o, float& x, float& z) {
            const JsonValue* vx = o.find("x");
            const JsonValue* vz = o.find("z");
            if (!vx || !vx->is_num() || !vz || !vz->is_num()) return false;
            x = static_cast<float>(vx->number(0.0));
            z = static_cast<float>(vz->number(0.0));
            return true;
        };
        float px = 0.0f, pz = 0.0f;
        const JsonValue* st = g.map_root.find("start");
        if (st && st->is_obj() && punkt(*st, px, pz) && blocked_zone_at(px, pz)) {
            issue_report(1, mapname + " Startpunkt",
                         "liegt in einer Block-Zone (Spieler steckt fest)");
        }
        if (JsonValue* ev2 = g.map_root.find("events"); ev2 && ev2->is_arr()) {
            for (int i = 0; i < static_cast<int>(ev2->arr.size()); ++i) {
                const JsonValue& e = ev2->arr[i];
                if (!e.is_obj() || !punkt(e, px, pz)) continue;
                if (blocked_zone_at(px, pz)) {
                    g_issue_ctx = {}; g_issue_ctx.event = i;   // B8: Sprungziel Event
                    issue_report(1, mapname + " Event #" + std::to_string(i + 1),
                                 "steht in einer Block-Zone (nicht erreichbar)");
                }
            }
            g_issue_ctx = {};
        }
        if (JsonValue* np = g.map_root.find("npcs"); np && np->is_arr()) {
            for (int i = 0; i < static_cast<int>(np->arr.size()); ++i) {
                const JsonValue& n = np->arr[i];
                if (!n.is_obj()) continue;
                const std::string nw = mapname + " NPC #" + std::to_string(i + 1);
                if (punkt(n, px, pz) && blocked_zone_at(px, pz)) {
                    issue_report(1, nw, "steht in einer Block-Zone (kommt nicht heraus)");
                }
                const JsonValue* pfad = n.find("path");
                if (!pfad || !pfad->is_arr()) continue;
                for (int j = 0; j < static_cast<int>(pfad->arr.size()); ++j) {
                    const JsonValue& wp = pfad->arr[j];
                    if (!wp.is_arr() || wp.arr.size() != 2) continue;
                    if (!wp.arr[0].is_num() || !wp.arr[1].is_num()) continue;
                    if (blocked_zone_at(static_cast<float>(wp.arr[0].number(0.0)),
                                        static_cast<float>(wp.arr[1].number(0.0)))) {
                        issue_report(1, nw + " Wegpunkt #" + std::to_string(j + 1),
                                     "liegt in einer Block-Zone");
                    }
                }
            }
        }
    }

    // Events: Trigger, Seiten, Bedingungen, Befehle
    JsonValue* evs = g.map_root.find("events");
    if (evs && evs->is_arr()) {
        for (int i = 0; i < static_cast<int>(evs->arr.size()); ++i) {
            g_issue_ctx = {}; g_issue_ctx.event = i;   // B8: Sprungziel Event
            const JsonValue& e = evs->arr[i];
            std::string w = mapname + " Event #" + std::to_string(i + 1);
            const JsonValue* ename = e.find("name");
            if (ename && ename->is_str() && !ename->str.empty()) {
                w += " ('" + ename->str + "')";
            }
            if (!e.is_obj()) { issue_report(2, w, "ist kein Objekt"); continue; }
            const JsonValue* trig = e.find("trigger");
            if (trig && trig->is_str() && !issue_known_trigger(trig->str)) {
                issue_report(1, w, "unbekannter Trigger '" + trig->str + "'");
            }
            const JsonValue* pages = e.find("pages");
            if (pages && pages->is_arr()) {
                for (int pi = 0; pi < static_cast<int>(pages->arr.size()); ++pi) {
                    g_issue_ctx.page = pi; g_issue_ctx.command = -1;   // B8: Seite
                    const JsonValue& pg = pages->arr[pi];
                    const std::string pw = w + " Seite " + std::to_string(pi + 1);
                    if (!pg.is_obj()) { issue_report(2, pw, "ist kein Objekt"); continue; }
                    const JsonValue* ptrig = pg.find("trigger");
                    if (ptrig && ptrig->is_str() && !issue_known_trigger(ptrig->str)) {
                        issue_report(1, pw, "unbekannter Trigger '" + ptrig->str + "'");
                    }
                    const JsonValue* cmds = pg.find("commands");
                    if (!cmds || !cmds->is_arr()) {
                        issue_report(2, pw, "'commands' fehlt/kein Array");
                    } else {
                        issues_scan_commands(*cmds, pw);
                    }
                    const JsonValue* cond = pg.find("conditions");
                    if (cond && cond->is_obj()) {
                        for (const auto& kv : cond->obj) {
                            if (kv.first != "switch" && kv.first != "variable") {
                                issue_report(1, pw, "unbekannte Bedingung '" +
                                             kv.first + "'");
                            }
                        }
                    }
                }
            } else {
                // Altes Format: Top-Level commands direkt am Event.
                const JsonValue* oldc = e.find("commands");
                if (oldc && oldc->is_arr()) issues_scan_commands(*oldc, w);
            }
        }
    }
    g_issue_ctx = {};
}

// ---- Probleme-Dialog (moduslos, F10) --------------------------------------
struct ProblemsDlgState {
    HWND win = nullptr;
    HWND list = nullptr;
    HWND lbl = nullptr;
    HWND filter = nullptr;
    // B8: Severity-Filter der Live-Problemliste. 0 = alle, 1 = nur Fehler,
    // 2 = nur Warnungen. Die Auswahl bleibt über einen Neu-Scan erhalten.
    int severity_filter = 0;
    // B8: sichtbare Zeile -> Index in g_issues (der Filter blendet Zeilen aus).
    std::vector<int> shown;
};
static ProblemsDlgState g_pb;

// B8: Doppelklick springt zum Auslöser (Event/Befehl/Objekt). Die Definition
// steht hinter open_event_at, weil sie g_ev/select_object braucht.
static void pb_jump_to(const EditorIssue& is);

// Passt ein Eintrag zum gewählten Severity-Filter? (B8)
static bool pb_matches(const EditorIssue& is) {
    if (g_pb.severity_filter == 1) return is.severity >= 2;   // nur Fehler
    if (g_pb.severity_filter == 2) return is.severity < 2;    // nur Warnungen
    return true;                                              // alle
}

static void pb_refresh() {
    if (!g_pb.list) return;
    SendMessageW(g_pb.list, LB_RESETCONTENT, 0, 0);
    g_pb.shown.clear();
    for (int i = 0; i < static_cast<int>(g_issues.size()); ++i) {
        const EditorIssue& is = g_issues[static_cast<size_t>(i)];
        if (!pb_matches(is)) continue;
        const std::string line = (is.severity >= 2 ? "[Fehler] " : "[Warnung] ") +
                                 is.area + ": " + is.text;
        const std::wstring w = utf8_to_wide(line);
        SendMessageW(g_pb.list, LB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(w.c_str()));
        g_pb.shown.push_back(i);
    }
    if (g_pb.lbl) {
        std::wstring c = std::to_wstring(g_pb.shown.size());
        if (g_pb.shown.size() != g_issues.size())
            c += L" von " + std::to_wstring(g_issues.size());
        c += L" Problem(e) — Doppelklick springt zum Auslöser, 'Neu scannen' prüft die Karte";
        SetWindowTextW(g_pb.lbl, c.c_str());
    }
    if (g_pb.win) {
        SetWindowTextW(g_pb.win,
                       (L"Probleme (" + std::to_wstring(g_issues.size()) + L")").c_str());
    }
}

static HWND pb_control(const wchar_t* cls, const wchar_t* text, DWORD style,
                       int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                             ui_px(x), ui_px(y), ui_px(w), ui_px(h), g_pb.win,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui_dialog_font()), TRUE);
    return c;
}

LRESULT CALLBACK problems_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            if (id == IDPB_SCAN)  { issues_scan_map(); pb_refresh(); return 0; }
            if (id == IDPB_CLOSE) { DestroyWindow(h); return 0; }
            // B8: sichtbare MapCheck-Regeln + Hinweise zum Beheben der Funde.
            if (id == IDPB_REGELN) {
                MessageBoxW(h, utf8_to_wide(issue_rules_text()).c_str(),
                            L"MapCheck-Regeln & Hinweise", MB_OK | MB_ICONINFORMATION);
                return 0;
            }
            if (id == IDPB_FILTER && HIWORD(wp) == CBN_SELCHANGE) {
                const LRESULT sel = SendMessageW(g_pb.filter, CB_GETCURSEL, 0, 0);
                g_pb.severity_filter = sel == CB_ERR ? 0 : static_cast<int>(sel);
                pb_refresh();
                return 0;
            }
            // B8: Doppelklick auf einen Fund springt zum Event/Befehl/Objekt.
            if (id == IDPB_LIST && HIWORD(wp) == LBN_DBLCLK) {
                const LRESULT row = SendMessageW(g_pb.list, LB_GETCURSEL, 0, 0);
                if (row != LB_ERR && row >= 0 &&
                    static_cast<size_t>(row) < g_pb.shown.size()) {
                    const int idx = g_pb.shown[static_cast<size_t>(row)];
                    if (idx >= 0 && static_cast<size_t>(idx) < g_issues.size())
                        pb_jump_to(g_issues[static_cast<size_t>(idx)]);
                }
                return 0;
            }
            return 0;
        }
        case WM_CLOSE:
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            if (g_pb.win == h) { g_pb.win = nullptr; g_pb.filter = nullptr; }
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void open_problems_dialog() {
    // Auch ein inzwischen reparierter Vorschaufehler muss verschwinden:
    // der letzte Scan kann sowohl älter als ein Fehler als auch älter als
    // dessen Behebung sein. F10 liest deshalb immer den aktuellen Zustand.
    issues_scan_map();
    if (g_pb.win) {
        pb_refresh();
        SetForegroundWindow(g_pb.win);
        return;
    }
    WNDCLASSW wc{};
    wc.lpfnWndProc = problems_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorProblemsDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    RECT mr;
    GetWindowRect(g.main, &mr);
    g_pb.win = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RuneEditorProblemsDlg",
                               L"Probleme",
                               WS_POPUP | WS_CAPTION | WS_SYSMENU,
                               mr.left + ui_px(200), mr.top + ui_px(140), ui_px(780), ui_px(430),
                               g.main, nullptr, GetModuleHandleW(nullptr), nullptr);
    g_pb.lbl = pb_control(L"Static", L"", 0, 12, 8, 520, 20, IDPB_L_COUNT);
    // B8: Severity-Filter rechts oben (alle / nur Fehler / nur Warnungen).
    g_pb.filter = pb_control(L"ComboBox", nullptr,
                             CBS_DROPDOWNLIST | WS_VSCROLL, 556, 6, 200, 200, IDPB_FILTER);
    SendMessageW(g_pb.filter, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Alle Probleme"));
    SendMessageW(g_pb.filter, CB_ADDSTRING, 1, reinterpret_cast<LPARAM>(L"Nur Fehler"));
    SendMessageW(g_pb.filter, CB_ADDSTRING, 2, reinterpret_cast<LPARAM>(L"Nur Warnungen"));
    SendMessageW(g_pb.filter, CB_SETCURSEL, static_cast<WPARAM>(g_pb.severity_filter), 0);
    g_pb.list = pb_control(L"ListBox", nullptr,
                           WS_VSCROLL | WS_BORDER | LBS_NOTIFY | LBS_HASSTRINGS,
                           12, 32, 744, 320, IDPB_LIST);
    pb_control(L"Button", L"Neu scannen", BS_PUSHBUTTON, 12, 360, 140, 28, IDPB_SCAN);
    pb_control(L"Button", L"Regeln && Hinweise", BS_PUSHBUTTON, 160, 360, 180, 28, IDPB_REGELN);
    pb_control(L"Button", L"Schließen", BS_PUSHBUTTON, 616, 360, 140, 28, IDPB_CLOSE);
    pb_refresh();
    tooltip_attach(g_pb.win);   // B9
    ShowWindow(g_pb.win, SW_SHOW);
    SetForegroundWindow(g_pb.win);
}

// ---- Log-Ansicht (moduslos, Ansicht-Menü) — B8 ----------------------------
// Zeigt die letzten Logzeilen (core::log_recent) mit Schwere-Filter. Der
// Ringpuffer liegt in core/log_buffer.h und wird kopflos getestet
// (tools/log_buffer_test.cpp); hier nur die Win32-Hülle.
enum { IDLOG_LIST = 5311, IDLOG_REFRESH = 5312, IDLOG_CLOSE = 5313,
       IDLOG_L_COUNT = 5314, IDLOG_FILTER = 5315 };
struct LogDlgState {
    HWND win = nullptr;
    HWND list = nullptr;
    HWND lbl = nullptr;
    HWND filter = nullptr;
    int level_filter = 0;   // 0 = alle, 1 = Warnungen+Fehler, 2 = nur Fehler
};
static LogDlgState g_log;

static void log_refresh() {
    if (!g_log.list) return;
    SendMessageW(g_log.list, LB_RESETCONTENT, 0, 0);
    const std::vector<std::string> zeilen = core::log_recent(g_log.level_filter);
    for (const std::string& z : zeilen) {
        const std::wstring w = utf8_to_wide(z);
        SendMessageW(g_log.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(w.c_str()));
    }
    // Neueste Zeile sichtbar halten.
    if (!zeilen.empty())
        SendMessageW(g_log.list, LB_SETTOPINDEX,
                     static_cast<WPARAM>(zeilen.size() - 1), 0);
    if (g_log.lbl) {
        std::wstring c = std::to_wstring(zeilen.size()) +
                         L" von " + std::to_wstring(core::log_buffer_size()) +
                         L" Logzeile(n) — 'Aktualisieren' liest den Puffer neu";
        SetWindowTextW(g_log.lbl, c.c_str());
    }
}

static HWND log_control(const wchar_t* cls, const wchar_t* text, DWORD style,
                        int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                             ui_px(x), ui_px(y), ui_px(w), ui_px(h), g_log.win,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui_dialog_font()), TRUE);
    return c;
}

LRESULT CALLBACK log_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            if (id == IDLOG_REFRESH) { log_refresh(); return 0; }
            if (id == IDLOG_CLOSE)   { DestroyWindow(h); return 0; }
            if (id == IDLOG_FILTER && HIWORD(wp) == CBN_SELCHANGE) {
                const LRESULT sel = SendMessageW(g_log.filter, CB_GETCURSEL, 0, 0);
                g_log.level_filter = sel == CB_ERR ? 0 : static_cast<int>(sel);
                log_refresh();
                return 0;
            }
            return 0;
        }
        case WM_CLOSE:
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            if (g_log.win == h) { g_log.win = nullptr; g_log.filter = nullptr; }
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void open_log_dialog() {
    if (g_log.win) {
        log_refresh();
        SetForegroundWindow(g_log.win);
        return;
    }
    WNDCLASSW wc{};
    wc.lpfnWndProc = log_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorLogDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    RECT mr;
    GetWindowRect(g.main, &mr);
    g_log.win = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RuneEditorLogDlg",
                                L"Log",
                                WS_POPUP | WS_CAPTION | WS_SYSMENU,
                                mr.left + ui_px(220), mr.top + ui_px(160), ui_px(780), ui_px(430),
                                g.main, nullptr, GetModuleHandleW(nullptr), nullptr);
    g_log.lbl = log_control(L"Static", L"", 0, 12, 8, 520, 20, IDLOG_L_COUNT);
    g_log.filter = log_control(L"ComboBox", nullptr,
                               CBS_DROPDOWNLIST | WS_VSCROLL, 556, 6, 200, 200, IDLOG_FILTER);
    SendMessageW(g_log.filter, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Alle Zeilen"));
    SendMessageW(g_log.filter, CB_ADDSTRING, 1, reinterpret_cast<LPARAM>(L"Warnungen + Fehler"));
    SendMessageW(g_log.filter, CB_ADDSTRING, 2, reinterpret_cast<LPARAM>(L"Nur Fehler"));
    SendMessageW(g_log.filter, CB_SETCURSEL, static_cast<WPARAM>(g_log.level_filter), 0);
    g_log.list = log_control(L"ListBox", nullptr,
                             WS_VSCROLL | WS_BORDER | LBS_NOTIFY | LBS_HASSTRINGS,
                             12, 32, 744, 320, IDLOG_LIST);
    log_control(L"Button", L"Aktualisieren", BS_PUSHBUTTON, 12, 360, 140, 28, IDLOG_REFRESH);
    log_control(L"Button", L"Schließen", BS_PUSHBUTTON, 616, 360, 140, 28, IDLOG_CLOSE);
    log_refresh();
    tooltip_attach(g_log.win);   // B9
    ShowWindow(g_log.win, SW_SHOW);
    SetForegroundWindow(g_log.win);
}

bool load_map(int index, bool departure_checked = false) {
    if (index < 0 || index >= static_cast<int>(g.map_files.size())) return false;
    if (!departure_checked && g.cur_map >= 0 && !prepare_map_departure()) return false;
    const std::string directory = g.project_dir + "\\maps";
    const std::string path = directory + "\\" + g.map_files[index];
    DocumentStore store;
    DocumentSnapshot snapshot;
    assets::Result result = store.open(g.root, g.project_name, true, g.map_files[index]);
    if (result == assets::Result::Ok) result = store.observe(snapshot);
    if (result == assets::Result::Ok && !snapshot.present) result = assets::Result::Missing;
    if (result != assets::Result::Ok) {
        issue_report(2, "Karte", "nicht sicher lesbar: " + path);
        core::log_error("Karte nicht sicher lesbar: " + path);
        document_result_notice(GetActiveWindow(), L"Karte nicht geladen", result, {}, directory);
        return false;
    }
    JsonValue loaded;
    const MapParseStatus parsed = map_parse_document(snapshot.bytes, loaded);
    if (parsed != MapParseStatus::Ok) {
        const wchar_t* reason = L"Ungültiges JSON.";
        switch (parsed) {
            case MapParseStatus::InvalidRoot: reason = L"Die Kartenwurzel ist kein Objekt."; break;
            case MapParseStatus::InvalidUtf8: reason = L"Die Karte enthält ungültiges UTF-8 oder Unicode."; break;
            case MapParseStatus::Nonfinite: reason = L"Eine Kommazahl ist nicht darstellbar und würde zu null werden."; break;
            case MapParseStatus::DuplicateObjects: reason = L"Der objects-Schlüssel ist mehrfach vorhanden."; break;
            case MapParseStatus::InvalidObjects: reason = L"objects ist keine Liste und würde sonst überschrieben."; break;
            default: break;
        }
        const std::wstring message = std::wstring(reason) +
            L"\r\nDie Karte wurde nicht geladen oder überschrieben. Bitte die Datei extern prüfen.";
        data_prompt(GetActiveWindow(), message.c_str(), L"Karte nicht geladen", MB_OK | MB_ICONERROR);
        issue_report(2, "Karte", "nicht sicher lesbar: " + path);
        core::log_error("Karte nicht sicher lesbar: " + path);
        return false;
    }
    cancel_object_drag();
    close_event_editor();   // Zeiger in map_root werden ungültig
    g.map_root = std::move(loaded);
    ++g.map_epoch;
    g.objects = g.map_root.find("objects");
    if (!g.objects || !g.objects->is_arr()) {
        // Karte ohne Objekte: leeres Array anlegen.
        g.objects = &g.map_root.set("objects", JsonValue::make_arr());
    }
    g.cur_map = index;
    g.sel_obj = -1;
    g.marker_selection = {};
    g.area_selecting = false;
    g.area_selection = {};
    refresh_project_start_marker();
    g.dirty = false;
    g.map_disk_present = true;
    g.map_disk_text = std::move(snapshot.bytes);
    // Schnappschüsse gehören zur vorherigen Karte und dürfen deren Objekte
    // niemals in die neu geladene Karte zurückschreiben.
    undo_history_clear(g.undo);
    undo_history_refresh();   // B9: offenes Verlaufs-Fenster zeigt keine alte Karte
    first_run_refresh();      // B9: Event-Schritt hängt an der aktuellen Karte

    // Terrain neu erzeugen (rechteckige Karten: width/height, alt: size).
    // Etappe 18d: regen_terrain behandelt Ein-Textur- und Splat-Boden.
    regen_terrain();

    // Kamera auf eine gute Übersichtsposition (Blick Richtung Kartenmitte).
    const float span = g.terrain->ready() ? std::max(g.terrain->width(), g.terrain->height()) : 240.0f;
    g.cam_pos = math::Vec3{ 0.0f, span * 0.10f + 8.0f, span * 0.18f };
    g.cam_yaw = math::PI;
    g.cam_pitch = -0.5f;
    g.cam_top_down = false;
    sync_top_down_menu();

    std::string name = "Karte";
    if (const JsonValue* n = g.map_root.find("name")) name = n->str;
    if (g.cur_map < static_cast<int>(g.map_names.size())) g.map_names[g.cur_map] = name;

    apply_map_atmosphere_editor();

    char buf[256];
    std::snprintf(buf, sizeof(buf), "Karte geladen: %s (%d Objekte)", name.c_str(),
                  static_cast<int>(g.objects->arr.size()));
    core::log_info(buf);
    issues_scan_map();   // Etappe 18h: Karte automatisch prüfen
    maptree_fill();      // Etappe 18k: Baum (Name + Auswahl) synchronisieren
    return true;
}

bool save_map() {
    if (g.cur_map < 0 || g.cur_map >= static_cast<int>(g.map_files.size())) return false;
    cancel_object_drag();
    // Moduslose Formulare und gepostete F6-Auswahlwechsel dürfen beim
    // Speichern nicht still ausgelassen werden.
    if (!resolve_event_editor()) return false;
    if (object_form_pending() && !apply_property_fields()) return false;
    if (!editor_json_utf8(g.map_root) || !editor_json_serializable(g.map_root)) {
        data_prompt(GetActiveWindow(), L"Die Karte enthält ungültiges Unicode oder eine nicht darstellbare Kommazahl. "
                                       L"Sie wird nicht überschrieben.",
                    L"Karte nicht gespeichert", MB_OK | MB_ICONERROR);
        return false;
    }
    const std::string directory = g.project_dir + "\\maps";
    const std::string path = directory + "\\" + g.map_files[g.cur_map];
    std::string output = json_write(g.map_root);
    DocumentStore store;
    DocumentRecovery recovery;
    assets::Result result = store.open(g.root, g.project_name, true, g.map_files[g.cur_map]);
    if (result == assets::Result::Ok) {
        const DocumentOutcome outcome = document_save_confirmed(
            store, g.map_disk_present, g.map_disk_text, output, [] {
                return data_prompt(GetActiveWindow(),
                    L"Die Kartendatei wurde seit dem Laden oder Speichern extern geändert oder entfernt. "
                    L"Trotzdem mit dem Editorstand überschreiben?",
                    L"Karten-Dateikonflikt", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES;
            }, recovery);
        if (outcome.cancelled) return false;
        result = outcome.result;
    }
    if (result != assets::Result::Ok) {
        issue_report(2, "Karte", "nicht sicher schreibbar: " + path);
        core::log_error("Karte nicht sicher schreibbar: " + path);
        document_result_notice(GetActiveWindow(), L"Karte nicht gespeichert", result, recovery, directory);
        return false;
    }
    g.map_disk_present = true;
    g.map_disk_text = std::move(output);
    g.dirty = false;
    core::log_info("Karte gespeichert: " + path);
    document_result_notice(GetActiveWindow(), L"Karte gespeichert", result, recovery, directory);
    return true;
}

// Vor Karten-/Projektwechsel zuerst das Formular klären, danach den
// gespeicherten Kartenstand. Auch bei fehlgeschlagenem Speichern wird nicht
// einfach die nächste Karte geladen.
bool prepare_map_departure() {
    cancel_object_drag();
    if (!resolve_event_editor() || !resolve_object_edits()) return false;
    if (!g.dirty) return true;
    HWND owner = GetActiveWindow();
    if (!owner) owner = g.main;
    const int choice = data_prompt(owner,
        L"Änderungen an der aktuellen Karte speichern?\r\n\r\n"
        L"Ja: speichern   Nein: verwerfen   Abbrechen: zurück",
        L"Karte wechseln", MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON3);
    if (choice == IDNO) return true;
    if (choice != IDYES) return false;
    if (save_map()) return true;
    data_prompt(owner, L"Die Karte konnte nicht gespeichert werden. Der Wechsel wurde abgebrochen.",
                L"Karte wechseln", MB_OK | MB_ICONERROR);
    return false;
}

// terrain an der Wurzel nur eindeutig und als Objekt bearbeiten. Das erstmalige
// Anhängen kann sowohl den Objektzeiger als auch F6-Befehlszeiger invalidieren.
JsonValue* writable_terrain() {
    HWND owner = GetActiveWindow();
    if (!owner) owner = g.main;
    if (!object_props_field_unique(g.map_root, "terrain")) {
        MessageBoxW(owner, L"terrain ist im Karten-JSON mehrfach vorhanden und kann hier nicht eindeutig geändert werden.",
                    L"Terrain", MB_OK | MB_ICONWARNING);
        return nullptr;
    }
    JsonValue* terrain = g.map_root.find("terrain");
    if (terrain && !terrain->is_obj()) {
        MessageBoxW(owner, L"terrain ist kein Objekt. Die Altdaten bleiben erhalten; bitte die Karte extern prüfen.",
                    L"Terrain", MB_OK | MB_ICONWARNING);
        return nullptr;
    }
    if (!terrain) {
        if (event_editor_open()) {
            MessageBoxW(owner, L"Bitte zuerst den Event-Editor schließen, bevor terrain angelegt wird.",
                        L"Terrain", MB_OK | MB_ICONINFORMATION);
            return nullptr;
        }
        terrain = &g.map_root.set("terrain", JsonValue::make_obj());
        g.objects = g.map_root.find("objects");
    }
    return terrain;
}

// ----------------------------------------------------------------------------
//  Etappe 18c: Tileset-Editor (modusloses Fenster)
//
//  Zeigt alle verfügbaren Boden-/Kachel-Texturen (prozedurale 8 + Projekt-
//  Importe) als Vorschau, setzt Boden-Textur + Kachelgrösse der aktuellen
//  Karte (terrain.texture / terrain.tile im Karten-JSON, live im Viewport)
//  und erzeugt eigene Kacheln (Farbe + Muster) als Projekt-Texturen.
// ----------------------------------------------------------------------------
enum {
    IDTS_LIST   = 4301,   // Liste aller Texturen
    IDTS_TILE   = 4303,   // Kachelgrösse (m) Edit
    IDTS_APPLY  = 4304,   // "Übernehmen" (Karte + Viewport)
    IDTS_SAVE   = 4305,   // "Als Projekt-Textur speichern"
    IDTS_EXPORT = 4306,   // "Kachel erzeugen" (Farbe + Muster -> neue Textur)
    IDTS_COLR   = 4307,   // Basisfarbe (hex)
    IDTS_COLR2  = 4308,   // Zweitfarbe (hex)
    IDTS_PAT    = 4309,   // Muster (Combobox: kein/punkte/streifen/rauschen)
    IDTS_NAME   = 4310,   // Name der neuen Kachel
    IDTS_CLOSE  = 4311,
    IDTS_PREVIEW = 4312,  // Vorschau (owner-drawn)
    IDTS_SPX    = 4313,   // Etappe 18d: Fläche X (m)
    IDTS_SPZ    = 4314,   // Fläche Z (m)
    IDTS_SPW    = 4315,   // Fläche Breite (m)
    IDTS_SPH    = 4316,   // Fläche Tiefe (m)
    IDTS_SPADD  = 4317,   // "Fläche hinzufügen"
    IDTS_SPDEL  = 4318,   // "Fläche entfernen"
    IDTS_SPLIST = 4319,   // Liste der Flächen
    // B7: XP-Tileset-Raster (8 Spalten) mit Grafikvorschau und Terrain-Feldern.
    IDTS_GRID       = 4320,  // Raster-Vorschau (owner-drawn, eigene Fensterklasse)
    IDTS_GRID_PICK  = 4321,  // Tileset-Bild aus pictures/tilesets wählen
    IDTS_GRID_SIZE  = 4322,  // Kachelgröße in Pixeln (32/48/64)
    IDTS_GRID_TAG   = 4323,  // Terrain-Tag der gewählten Kachel (0..7)
    IDTS_GRID_SET   = 4324,  // Tag auf die gewählte Kachel setzen
    IDTS_GRID_INFO  = 4325,  // Kachel / Zeile / Spalte / Tilemap-ID
    IDTS_GRID_SAVE  = 4326,  // Tileset-Angaben ins Projekt speichern
    IDTS_BLEND      = 4327,  // Übergangsbreite in Metern (weiche Boden-Kanten)
};

struct TileDlgState {
    HWND win = nullptr;
    HWND list = nullptr;
    HWND preview = nullptr;
    HWND splist = nullptr;           // Etappe 18d: Flächen-Liste
    std::vector<std::string> names;   // Texturen in Listenreihenfolge
    std::string sel;                  // aktuell gewählte Textur
    std::string project, map_file, texture_before, tile_before;
    std::uint64_t map_epoch = 0, project_epoch = 0;
    bool texture_indices_safe = true, splat_indices_safe = true;
    // B5: Scroll-/Resize-Ausschnitt wie bei F6/F9 (event_view_win.h).
    EventViewState view;
    // B7: XP-Tileset-Raster. Das Bild kommt aus pictures/tilesets, die
    // Terrain-Tags je Kachel liegen im Projekt (system.json "tileset").
    HWND grid = nullptr, grid_info = nullptr, grid_tag = nullptr, grid_size = nullptr;
    std::string grid_image;            // Asset-Schlüssel, z. B. pictures/tilesets/welt.png
    std::vector<uint8_t> grid_px;      // BGRA, oben links (für StretchDIBits)
    int grid_w = 0, grid_h = 0;
    int grid_tile_size = 32;           // Kachelgröße in Pixeln
    int grid_tile = -1;                // gewählte Kachel im Raster
    TilesetTerrain grid_tags;          // Terrain-Tag je Kachel
    std::string blend_before;          // Übergangsbreite beim Öffnen
};
static TileDlgState g_ts;

// B7: Grafik-Browser (Definition in graphic_browser_win.h, weiter unten).
static bool gb_browse_graphic(HWND owner, const char* collection, std::string& out_key);

// Text eines Kind-Controls (Edit) im Tileset-Fenster als UTF-8.
std::string ts_text(int id) {
    HWND control = GetDlgItem(g_ts.win, id);
    if (!control) return {};
    const int length = GetWindowTextLengthW(control);
    if (length <= 0) return {};
    std::wstring buf(static_cast<size_t>(length) + 1, L'\0');
    GetWindowTextW(control, &buf[0], static_cast<int>(buf.size()));
    return wide_to_utf8(buf.c_str());
}

bool ts_same_project() {
    if (g_ts.project_epoch == g.project_epoch && g_ts.project == g.project_dir) return true;
    MessageBoxW(g_ts.win, L"Das Projekt wurde gewechselt. Bitte das Tileset-Fenster "
                          L"schließen und erneut öffnen, bevor Daten geändert werden.",
                L"Terrain", MB_OK | MB_ICONWARNING);
    return false;
}

bool ts_same_map() {
    if (!ts_same_project()) return false;
    if (g_ts.map_epoch == g.map_epoch && g.cur_map >= 0 &&
        static_cast<size_t>(g.cur_map) < g.map_files.size() &&
        g_ts.map_file == g.map_files[static_cast<size_t>(g.cur_map)]) return true;
    MessageBoxW(g_ts.win, L"Die Karte wurde gewechselt oder neu geladen. Bitte das Tileset-Fenster "
                          L"schließen und erneut öffnen, bevor Daten geändert werden.",
                L"Terrain", MB_OK | MB_ICONWARNING);
    return false;
}

// Eigene Kachel prozedural erzeugen (Basisfarbe + Zweitfarbe + Muster),
// 64x64 RGBA - gleiche Grösse wie die Ruby-Texturen.
std::vector<uint8_t> make_pattern_tile(const std::string& base_hex,
                                       const std::string& pat,
                                       const std::string& sec_hex) {
    uint32_t base = parse_hex_color(base_hex);
    uint32_t sec  = parse_hex_color(sec_hex);
    if (base == 0) base = 0x88B055;   // Gras-Default bei Unsinn
    if (sec == 0)  sec  = 0x6A8A3F;
    const int R1 = static_cast<int>((base >> 16) & 0xFF);
    const int G1 = static_cast<int>((base >> 8) & 0xFF);
    const int B1 = static_cast<int>(base & 0xFF);
    const int R2 = static_cast<int>((sec >> 16) & 0xFF);
    const int G2 = static_cast<int>((sec >> 8) & 0xFF);
    const int B2 = static_cast<int>(sec & 0xFF);

    // Deterministischer Zufall (LCG) - gleiche Kachel bei gleicher Eingabe.
    uint32_t st = 12345u;
    auto rnd = [&]() {
        st = (st * 1103515245u + 12345u) & 0x7FFFFFFFu;
        return static_cast<float>(st) / 2147483647.0f;
    };

    std::vector<uint8_t> px(64 * 64 * 4, 255);
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            float u = rnd() * 2.0f - 1.0f;
            int R = R1, G = G1, B = B1;
            if (pat == "punkte" && (x % 8) == 0 && (y % 8) == 0) {
                R = R2; G = G2; B = B2;
            } else if (pat == "streifen" && (((x + y) / 4) % 2) == 0) {
                R = R2; G = G2; B = B2;
            } else if (pat == "rauschen") {
                R = static_cast<int>((R + R2) * 0.5f + u * 22.0f);
                G = static_cast<int>((G + G2) * 0.5f + u * 22.0f);
                B = static_cast<int>((B + B2) * 0.5f + u * 22.0f);
            } else {
                R = static_cast<int>(R + u * 9.0f);
                G = static_cast<int>(G + u * 9.0f);
                B = static_cast<int>(B + u * 9.0f);
            }
            const int i = (y * 64 + x) * 4;
            px[i]     = static_cast<uint8_t>(std::min(255, std::max(0, R)));
            px[i + 1] = static_cast<uint8_t>(std::min(255, std::max(0, G)));
            px[i + 2] = static_cast<uint8_t>(std::min(255, std::max(0, B)));
            px[i + 3] = 255;
        }
    }
    return px;
}

// ----------------------------------------------------------------------------
//  B7: XP-Tileset-Raster im Tileset-Editor.
//
//  Ein Tileset-Bild aus pictures/tilesets wird im 8-Spalten-Raster gezeigt
//  (XP-Regel), eine Kachel ist per Klick wählbar und trägt einen Terrain-Tag
//  (0..7). Die Rechnung dazu steht portabel in editor/tileset_grid.h.
//  Gespeichert wird im Projekt (system.json "tileset"), nicht in der Karte:
//  wie in XP gehört das Tileset zum System, die Karte verweist nur darauf.
// ----------------------------------------------------------------------------

// Tileset-Bild laden und in BGRA für die DIB-Ausgabe wandeln.
void ts_grid_load(const std::string& key) {
    g_ts.grid_image = key;
    g_ts.grid_px.clear();
    g_ts.grid_w = g_ts.grid_h = 0;
    g_ts.grid_tile = -1;
    if (key.empty()) return;
    std::string rel = key;
    std::replace(rel.begin(), rel.end(), '/', '\\');
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
    if (!decode_image_wic(g.project_dir + "\\" + rel, w, h, rgba)) {
        core::log_warn("Tileset-Bild nicht lesbar: " + key);
        return;
    }
    if (w <= 0 || h <= 0 || rgba.size() < static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4)
        return;
    std::vector<uint8_t> bgra(rgba.size());
    texture_rgba_to_bgra(rgba.data(), bgra.data(),
                         static_cast<std::size_t>(w) * static_cast<std::size_t>(h));
    g_ts.grid_px = std::move(bgra);
    g_ts.grid_w = w;
    g_ts.grid_h = h;
    if (!tileset_image_valid(w, h, g_ts.grid_tile_size))
        core::log_warn("Tileset-Bild passt nicht ins 8-Spalten-Raster (" + std::to_string(w) +
                       "x" + std::to_string(h) + " bei " + std::to_string(g_ts.grid_tile_size) + " px)");
}

// Infozeile unter dem Raster: Kachel, Zeile/Spalte, Tilemap-ID, Terrain-Tag.
void ts_grid_info() {
    if (!g_ts.grid_info) return;
    std::wstring text;
    if (g_ts.grid_px.empty()) {
        text = L"Kein Tileset-Bild gewählt";
    } else if (!tileset_image_valid(g_ts.grid_w, g_ts.grid_h, g_ts.grid_tile_size)) {
        text = L"Bild passt nicht ins 8-Spalten-Raster (" + std::to_wstring(g_ts.grid_w) +
               L"x" + std::to_wstring(g_ts.grid_h) + L" px)";
    } else if (g_ts.grid_tile < 0) {
        text = std::to_wstring(tileset_tile_count(g_ts.grid_h, g_ts.grid_tile_size)) +
               L" Kacheln - eine Kachel anklicken";
    } else {
        const int zeile = g_ts.grid_tile / TILESET_COLUMNS + 1;
        const int spalte = g_ts.grid_tile % TILESET_COLUMNS + 1;
        text = L"Kachel " + std::to_wstring(g_ts.grid_tile) + L" (Zeile " + std::to_wstring(zeile) +
               L", Spalte " + std::to_wstring(spalte) + L") - Tilemap-ID " +
               std::to_wstring(tileset_tilemap_id(g_ts.grid_tile)) + L" - Terrain " +
               std::to_wstring(g_ts.grid_tags.at(g_ts.grid_tile));
    }
    SetWindowTextW(g_ts.grid_info, text.c_str());
}

// Raster zeichnen: Bild in 8 Spalten, Gitterlinien, Auswahlrahmen und
// Terrain-Tags als kleine Ziffer in der Ecke jeder Kachel.
void draw_tileset_grid(HWND hwnd) {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int W = static_cast<int>(rc.right - rc.left), H = static_cast<int>(rc.bottom - rc.top);
    HBRUSH grund = CreateSolidBrush(RGB(32, 35, 42));
    FillRect(dc, &rc, grund);
    DeleteObject(grund);
    SetBkMode(dc, TRANSPARENT);
    if (W <= 0 || H <= 0) { EndPaint(hwnd, &ps); return; }
    if (g_ts.grid_px.empty() || g_ts.grid_w <= 0 || g_ts.grid_h <= 0) {
        SetTextColor(dc, RGB(140, 146, 158));
        RECT text = rc;
        DrawTextW(dc, L"Tileset-Bild wählen...", -1, &text,
                  DT_CENTER | DT_VCENTER | DT_WORDBREAK);
        EndPaint(hwnd, &ps);
        return;
    }

    // Bildausschnitt: so viel wie ins Fenster passt, ganzzahlig skaliert.
    const int scale = tileset_preview_scale(g_ts.grid_w, g_ts.grid_h, W - 2, H - 2);
    const int bild_w = g_ts.grid_w * scale, bild_h = g_ts.grid_h * scale;
    const int ox = 1, oy = 1;   // oben links: die erste Kachel soll sichtbar sein
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = g_ts.grid_w;
    bi.bmiHeader.biHeight = -g_ts.grid_h;   // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchDIBits(dc, ox, oy, std::min(bild_w, W - ox), std::min(bild_h, H - oy),
                  0, 0, g_ts.grid_w, g_ts.grid_h, g_ts.grid_px.data(), &bi,
                  DIB_RGB_COLORS, SRCCOPY);

    const int kachel = g_ts.grid_tile_size * scale;
    if (kachel > 0 && tileset_image_valid(g_ts.grid_w, g_ts.grid_h, g_ts.grid_tile_size)) {
        // Gitterlinien im 8-Spalten-Raster.
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(70, 76, 90));
        HGDIOBJ alt_pen = SelectObject(dc, pen);
        const int spalten = TILESET_COLUMNS;
        const int zeilen = tileset_rows_for_height(g_ts.grid_h, g_ts.grid_tile_size);
        for (int s = 0; s <= spalten; ++s) {
            const int x = ox + s * kachel;
            if (x >= W) break;
            MoveToEx(dc, x, oy, nullptr);
            LineTo(dc, x, std::min(oy + zeilen * kachel, H));
        }
        for (int z = 0; z <= zeilen; ++z) {
            const int y = oy + z * kachel;
            if (y >= H) break;
            MoveToEx(dc, ox, y, nullptr);
            LineTo(dc, std::min(ox + spalten * kachel, W), y);
        }
        SelectObject(dc, alt_pen);
        DeleteObject(pen);

        // Terrain-Tags: nur echte Angaben (nicht 0) als Ziffer unten rechts.
        SetTextColor(dc, RGB(255, 226, 120));
        HFONT klein = CreateFontW(-ui_px(10), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        HGDIOBJ alt_font = SelectObject(dc, klein);
        for (int z = 0; z < zeilen; ++z) {
            for (int s = 0; s < spalten; ++s) {
                const int index = z * TILESET_COLUMNS + s;
                const int tag = g_ts.grid_tags.at(index);
                if (tag == 0) continue;
                RECT feld{ ox + s * kachel, oy + z * kachel,
                           ox + (s + 1) * kachel - 1, oy + (z + 1) * kachel - 1 };
                if (feld.left >= W || feld.top >= H) continue;
                const std::wstring ziffer = std::to_wstring(tag);
                DrawTextW(dc, ziffer.c_str(), -1, &feld, DT_RIGHT | DT_BOTTOM | DT_SINGLELINE);
            }
        }
        SelectObject(dc, alt_font);
        DeleteObject(klein);

        // Auswahlrahmen um die gewählte Kachel.
        const TilesetRect treffer = tileset_tile_rect(g_ts.grid_tile, g_ts.grid_tile_size, g_ts.grid_h);
        if (treffer.valid) {
            HPEN rahmen = CreatePen(PS_SOLID, 2, RGB(120, 200, 255));
            HGDIOBJ alt_rahmen = SelectObject(dc, rahmen);
            HGDIOBJ alt_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
            Rectangle(dc, ox + treffer.x * scale, oy + treffer.y * scale,
                      ox + (treffer.x + treffer.w) * scale + 1,
                      oy + (treffer.y + treffer.h) * scale + 1);
            SelectObject(dc, alt_brush);
            SelectObject(dc, alt_rahmen);
            DeleteObject(rahmen);
        }
    }
    EndPaint(hwnd, &ps);
}

// Klick im Raster -> Kachel wählen und den Tag-Editor mitführen.
void ts_grid_click(int px, int py) {
    if (g_ts.grid_px.empty() || !g_ts.grid_w || !g_ts.grid_h) return;
    RECT rc{};
    GetClientRect(g_ts.grid, &rc);
    const int W = static_cast<int>(rc.right - rc.left), H = static_cast<int>(rc.bottom - rc.top);
    const int scale = tileset_preview_scale(g_ts.grid_w, g_ts.grid_h, W - 2, H - 2);
    TilesetRect ansicht;
    ansicht.valid = true;
    ansicht.x = 1;
    ansicht.y = 1;
    ansicht.w = g_ts.grid_w * scale;
    ansicht.h = g_ts.grid_h * scale;
    const int treffer = tileset_preview_hit(px, py, ansicht, scale, g_ts.grid_tile_size, g_ts.grid_h);
    if (treffer < 0) return;
    g_ts.grid_tile = treffer;
    if (g_ts.grid_tag) SendMessageW(g_ts.grid_tag, CB_SETCURSEL, g_ts.grid_tags.at(treffer), 0);
    ts_grid_info();
    InvalidateRect(g_ts.grid, nullptr, FALSE);
}

// Terrain-Tag auf die gewählte Kachel setzen.
void ts_grid_set_tag() {
    if (g_ts.grid_tile < 0) { status_mode(L"Erst eine Kachel im Raster anklicken"); return; }
    const int sel = g_ts.grid_tag
        ? static_cast<int>(SendMessageW(g_ts.grid_tag, CB_GETCURSEL, 0, 0)) : 0;
    if (!tileset_terrain_valid(sel)) return;
    if (!g_ts.grid_tags.set(g_ts.grid_tile, sel)) return;
    ts_grid_info();
    InvalidateRect(g_ts.grid, nullptr, FALSE);
    status_mode(L"Terrain-Tag gesetzt - zum Behalten \"Tileset speichern\"");
}

// Tileset-Angaben aus system.json lesen (Bild, Kachelgröße, Terrain-Tags).
void ts_grid_read() {
    g_ts.grid_tags.tags.clear();
    g_ts.grid_tile_size = 32;
    std::string text;
    if (g.project_name.empty() || !read_file(g.project_dir + "\\system.json", text)) return;
    JsonValue system;
    if (!project_start_parse(text, system)) return;
    const JsonValue* ts = system.find("tileset");
    if (!ts || !ts->is_obj()) return;
    const JsonValue* bild = ts->find("image");
    const JsonValue* px = ts->find("tile_size");
    const JsonValue* tags = ts->find("terrain_tags");
    if (px && px->is_num() && std::isfinite(px->number())) {
        const int wert = static_cast<int>(px->number());
        if (wert == 32 || wert == 48 || wert == 64) g_ts.grid_tile_size = wert;
    }
    if (tags && tags->is_arr()) {
        for (const JsonValue& e : tags->arr) {
            const int tag = e.is_num() && std::isfinite(e.number()) ? static_cast<int>(e.number()) : 0;
            g_ts.grid_tags.tags.push_back(tileset_terrain_valid(tag) ? tag : 0);
        }
    }
    if (bild && bild->is_str() && !bild->str.empty()) ts_grid_load(bild->str);
}

// Tileset-Angaben ins Projekt speichern. Wie der Kartenbaum über den
// DocumentStore, damit ein fremder Schreibzugriff nicht still überschrieben wird.
bool ts_grid_save() {
    if (g.project_name.empty()) return false;
    DocumentStore store;
    DocumentSnapshot snapshot;
    DocumentRecovery recovery;
    assets::Result result = store.open(g.root, g.project_name, false, "system.json");
    if (result == assets::Result::Ok) result = store.observe(snapshot);
    if (result == assets::Result::Ok && !snapshot.present) result = assets::Result::Missing;
    if (result != assets::Result::Ok) {
        document_result_notice(g_ts.win, L"Tileset nicht gespeichert", result, recovery, g.project_dir);
        return false;
    }
    JsonValue system;
    if (!project_start_parse(snapshot.bytes, system)) {
        data_prompt(g_ts.win, L"system.json ist nicht als gültiges Projektobjekt lesbar. "
                             L"Das Tileset bleibt unverändert.",
                    L"Tileset", MB_OK | MB_ICONERROR);
        return false;
    }
    JsonValue tileset = JsonValue::make_obj();
    tileset.set("image", JsonValue::make_str(g_ts.grid_image));
    tileset.set("tile_size", JsonValue::make_num(g_ts.grid_tile_size, true));
    tileset.set("columns", JsonValue::make_num(TILESET_COLUMNS, true));
    JsonValue tags = JsonValue::make_arr();
    const int anzahl = tileset_tile_count(g_ts.grid_h, g_ts.grid_tile_size);
    for (int tag : g_ts.grid_tags.trimmed(anzahl)) tags.arr.push_back(JsonValue::make_num(tag, true));
    tileset.set("terrain_tags", std::move(tags));
    system.set("tileset", std::move(tileset));
    result = store.save(snapshot, json_write(system), recovery);
    if (result != assets::Result::Ok) {
        document_result_notice(g_ts.win, L"Tileset nicht gespeichert", result, recovery, g.project_dir);
        return false;
    }
    core::log_info("Tileset gespeichert: " + (g_ts.grid_image.empty() ? std::string("(kein Bild)")
                                                                      : g_ts.grid_image));
    status_mode(L"Tileset im Projekt gespeichert");
    return true;
}

// Kachelgröße umstellen: dieselbe Grafik ergibt dann ein anderes Raster.
void ts_grid_set_size(int px) {
    if (px != 32 && px != 48 && px != 64) return;
    if (px == g_ts.grid_tile_size) return;
    g_ts.grid_tile_size = px;
    g_ts.grid_tile = -1;
    ts_grid_info();
    if (g_ts.grid) InvalidateRect(g_ts.grid, nullptr, FALSE);
}

// Vorschau zeichnen: RGBA-Puffer -> 32bpp-DIB -> StretchBlt (quadratisch).
void draw_tileset_preview(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    FillRect(dc, &rc, reinterpret_cast<HBRUSH>(GetStockObject(DKGRAY_BRUSH)));

    if (!g_ts.sel.empty()) {
        std::vector<uint8_t> px;
        int w = 0, h = 0;
        std::size_t expected = 0;
        if (g.renderer && g.renderer->texture_rgba(g_ts.sel, px, w, h) &&
            world::texture_byte_count(w, h, expected) && px.size() == expected) {
            BITMAPINFO bi{};
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = w;
            bi.bmiHeader.biHeight = -h;   // top-down
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            void* bits = nullptr;
            HBITMAP dib = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
            if (dib && bits) {
                texture_rgba_to_bgra(px.data(), static_cast<std::uint8_t*>(bits), px.size() / 4);
                HDC mem = CreateCompatibleDC(dc);
                HGDIOBJ old = SelectObject(mem, dib);
                const int W = rc.right - rc.left, H = rc.bottom - rc.top;
                const int side = std::max(1, std::min(W, H) - 8);
                StretchBlt(dc, (W - side) / 2, (H - side) / 2, side, side,
                           mem, 0, 0, w, h, SRCCOPY);
                SelectObject(mem, old);
                DeleteDC(mem);
                DeleteObject(dib);
            }
        }
    }
    EndPaint(hwnd, &ps);
}

// Tileset-Liste neu füllen (nach Kachelerzeugung).
void ts_fill_list() {
    SendMessageW(g_ts.list, LB_RESETCONTENT, 0, 0);
    g_ts.names = mat_all_names();
    g_ts.texture_indices_safe = true;
    LRESULT selected = -1;
    for (std::size_t i = 0; i < g_ts.names.size(); ++i) {
        const std::wstring label = utf8_to_wide(g_ts.names[i]);
        const LRESULT item = SendMessageW(g_ts.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        if (item == LB_ERR || item == LB_ERRSPACE ||
            SendMessageW(g_ts.list, LB_SETITEMDATA, static_cast<WPARAM>(item), static_cast<LPARAM>(i)) == LB_ERR) {
            g_ts.texture_indices_safe = false;
            continue;
        }
        if (g_ts.names[i] == g_ts.sel) selected = item;
    }
    if (selected >= 0) SendMessageW(g_ts.list, LB_SETCURSEL, static_cast<WPARAM>(selected), 0);
    if (!g_ts.texture_indices_safe)
        status_mode(L"Texturliste unvollständig — Auswahl gesperrt; F7 erneut öffnen");
}

// Etappe 18d: Splat-Flächen-Liste im Tileset-Dialog neu füllen (Format:
// "textur @ (x, z) 30x12"). Auswahl merken.
void ts_fill_splats() {
    const int sel_before = static_cast<int>(
        SendMessageW(g_ts.splist, LB_GETCURSEL, 0, 0));
    SendMessageW(g_ts.splist, LB_RESETCONTENT, 0, 0);
    g_ts.splat_indices_safe = true;
    const JsonValue* t = g.map_root.find("terrain");
    const JsonValue* list = t && t->is_obj() ? t->find("splats") : nullptr;
    const SplatListModel model = splat_list_model(list);
    // Auch ungültige Einträge sichtbar lassen. Der Listeneintrag trägt den
    // Originalindex; gefilterte Vorschauen dürfen nie einen anderen löschen.
    for (const SplatListRow& row : model.rows) {
        std::wstring label;
        if (row.valid) {
            const world::SplatRect& s = row.splat;
            std::wstring name = utf8_to_wide(s.tex);
            if (name.size() > 60) name = name.substr(0, 57) + L"...";
            wchar_t buf[160] = {};
            swprintf(buf, 160, L"%ls @ (%g, %g) %gx%g", name.c_str(), s.x, s.z, s.w, s.h);
            label = buf;
        } else label = L"#" + std::to_wstring(row.original_index + 1) + L" [ungültige Fläche]";
        const LRESULT item = SendMessageW(g_ts.splist, LB_ADDSTRING, 0,
                                           reinterpret_cast<LPARAM>(label.c_str()));
        if (item == LB_ERR || item == LB_ERRSPACE ||
            SendMessageW(g_ts.splist, LB_SETITEMDATA, static_cast<WPARAM>(item),
                         static_cast<LPARAM>(row.original_index)) == LB_ERR)
            g_ts.splat_indices_safe = false;
    }
    if (model.omitted) {
        const std::wstring more = L"[" + std::to_wstring(model.omitted) + L" weitere ausgeblendet]";
        const LRESULT item = SendMessageW(g_ts.splist, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(more.c_str()));
        if (item == LB_ERR || item == LB_ERRSPACE ||
            SendMessageW(g_ts.splist, LB_SETITEMDATA, static_cast<WPARAM>(item), static_cast<LPARAM>(-1)) == LB_ERR)
            g_ts.splat_indices_safe = false;
    }
    if (!g_ts.splat_indices_safe)
        status_mode(L"Flächenliste unvollständig — Löschen gesperrt; F7 erneut öffnen");
    if (sel_before >= 0 && sel_before < SendMessageW(g_ts.splist, LB_GETCOUNT, 0, 0))
        SendMessageW(g_ts.splist, LB_SETCURSEL, sel_before, 0);
}

LRESULT CALLBACK tileset_dlg_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    // Auch bereits gepostete Aktionen dürfen während einer Datenrückfrage
    // keine Karte oder Liste ändern (MessageBox pumpt Nachrichten weiter).
    if (g.data_prompt_active) {
        if (msg == WM_COMMAND) {
            if (LOWORD(wp) == IDTS_LIST &&
                (HIWORD(wp) == LBN_SELCHANGE || HIWORD(wp) == LBN_DBLCLK)) {
                const auto it = std::find(g_ts.names.begin(), g_ts.names.end(), g_ts.sel);
                const LPARAM original = g_ts.texture_indices_safe && it != g_ts.names.end()
                    ? static_cast<LPARAM>(it - g_ts.names.begin()) : -1;
                listbox_select_data(g_ts.list, original);
            }
            return 0;
        }
        if (msg == WM_CLOSE) return 0;
    }
    // B5: Scrollen, Mausrad, Rand-Resize und DPI-Wechsel wie bei F6/F9 — aber
    // nur für das Dialogfenster. Das Vorschau-Kind nutzt dieselbe Fensterklasse
    // (und damit diese Proc) und darf den Ausschnitt nicht mitsteuern.
    if (h == g_ts.win && event_view_message(g_ts.view, h, msg, wp, lp)) return 0;
    switch (msg) {
        case WM_PAINT:
            if (h == g_ts.preview) { draw_tileset_preview(h); return 0; }
            if (h == g_ts.grid) { draw_tileset_grid(h); return 0; }   // B7
            break;
        case WM_LBUTTONDOWN:
            // B7: Kachel im XP-Raster wählen. Nur das Raster-Kind, nicht der Dialog.
            if (h == g_ts.grid) {
                ts_grid_click(static_cast<int>(static_cast<short>(LOWORD(lp))),
                              static_cast<int>(static_cast<short>(HIWORD(lp))));
                return 0;
            }
            break;
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            const int code = HIWORD(wp);
            // F5 arbeitet auf einer vollständigen Kartenkopie; eine bereits
            // gepostete F7-Aktion darf diese Kopie nicht überholen und später
            // vom F5-OK wieder überschrieben werden. F2 bearbeitet dagegen
            // nur seine Felder auf dem aktuellen Baum.
            if (g.props_dlg && g.dlg_mode != 1 &&
                (id == IDTS_APPLY || id == IDTS_SPADD || id == IDTS_SPDEL ||
                 id == IDTS_EXPORT || id == IDTS_SAVE)) return 0;
            if (id == IDTS_LIST && (code == LBN_SELCHANGE || code == LBN_DBLCLK)) {
                if (!g_ts.texture_indices_safe) {
                    SendMessageW(g_ts.list, LB_SETCURSEL, static_cast<WPARAM>(-1), 0);
                    status_mode(L"Texturliste unvollständig — Auswahl gesperrt; F7 erneut öffnen");
                    return 0;
                }
                const LRESULT sel = SendMessageW(g_ts.list, LB_GETCURSEL, 0, 0);
                const LRESULT original = sel == LB_ERR ? LB_ERR :
                    SendMessageW(g_ts.list, LB_GETITEMDATA, static_cast<WPARAM>(sel), 0);
                if (original >= 0 && static_cast<std::size_t>(original) < g_ts.names.size()) {
                    g_ts.sel = g_ts.names[static_cast<std::size_t>(original)];
                    // Etappe 18e: im Mal-Modus die Pinseltextur mitführen.
                    if (g.paint_mode) {
                        g.paint_tex = g_ts.sel;
                        status_mode((L"Boden malen: " + utf8_to_wide(g.paint_tex) +
                                     L" | Pinsel " + std::to_wstring(static_cast<int>(g.paint_size)) +
                                     L" m | Shift = Radierer").c_str());
                    }
                    InvalidateRect(g_ts.preview, nullptr, TRUE);
                }
                return 0;
            }
            // B7: Tileset-Bild aus pictures/tilesets wählen (Grafik-Browser mit
            // Vorschau, Ordnern und Drag&Drop-Import).
            if (id == IDTS_GRID_PICK) {
                std::string key;
                if (gb_browse_graphic(g_ts.win, "tilesets", key)) {
                    ts_grid_load(key);
                    ts_grid_info();
                    if (g_ts.grid) InvalidateRect(g_ts.grid, nullptr, FALSE);
                    status_mode(g_ts.grid_px.empty()
                        ? L"Tileset-Bild nicht lesbar"
                        : L"Tileset-Bild geladen - zum Behalten \"Tileset speichern\"");
                }
                return 0;
            }
            if (id == IDTS_GRID_SIZE && code == CBN_SELCHANGE) {
                const int sel = static_cast<int>(SendMessageW(g_ts.grid_size, CB_GETCURSEL, 0, 0));
                ts_grid_set_size(sel == 1 ? 48 : (sel == 2 ? 64 : 32));
                return 0;
            }
            if (id == IDTS_GRID_SET) { ts_grid_set_tag(); return 0; }
            if (id == IDTS_GRID_SAVE) { ts_grid_save(); return 0; }
            if (id == IDTS_APPLY) {
                if (g.cur_map >= 0) {
                    if (!ts_same_map()) return 0;
                    const std::string tile_text = ts_text(IDTS_TILE);
                    TileFormEdit edit;
                    try {
                        edit = tile_form_prepare(g.map_root.find("terrain"), g_ts.texture_before,
                                                 g_ts.sel, g_ts.tile_before, tile_text,
                                                 g_ts.blend_before, ts_text(IDTS_BLEND));
                    } catch (const std::bad_alloc&) {
                        MessageBoxW(g_ts.win, L"Nicht genügend Speicher; die Kartendaten wurden nicht geändert.",
                                    L"Terrain", MB_OK | MB_ICONERROR);
                        return 0;
                    } catch (const std::length_error&) {
                        MessageBoxW(g_ts.win, L"Terrain-Daten zu groß; die Kartendaten wurden nicht geändert.",
                                    L"Terrain", MB_OK | MB_ICONERROR);
                        return 0;
                    }
                    if (!edit.ok) {
                        MessageBoxW(g_ts.win, utf8_to_wide(edit.error).c_str(), L"Terrain",
                                    MB_OK | MB_ICONWARNING);
                        return 0;
                    }
                    if (!edit.changed) { status_mode(L"Boden unverändert"); return 0; }
                    if (edit.replaces_invalid && data_prompt(g_ts.win,
                        L"Die Änderung ersetzt ungültige vorhandene Terrain-Daten. Trotzdem übernehmen?",
                        L"Terrain", MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES) return 0;
                    if (!ts_same_map()) return 0;
                    const std::string vorher = json_write(g.map_root);
                    JsonValue* ter = writable_terrain();
                    if (!ter) return 0;
                    push_undo_text("Boden gemalt", vorher);   // Z8: Bodenwechsel rückgängig
                    *ter = std::move(edit.value);
                    g_ts.texture_before = g_ts.sel;
                    g_ts.tile_before = tile_text;
                    g_ts.blend_before = ts_text(IDTS_BLEND);
                    regen_terrain();          // entscheidet Ein-Textur- oder Splat-Pfad
                    g.dirty = true;
                    update_title();
                    ts_fill_splats();
                    status_mode(L"Boden übernommen");
                    core::log_info("Boden umgestellt: " + g_ts.sel);
                } else {
                    core::log_warn("Tileset: keine Textur gewählt oder keine Karte offen");
                    status_mode(L"Keine Textur gewählt");
                }
                return 0;
            }
            // Etappe 18d: Fläche mit der gewählten Textur hinzufügen.
            if (id == IDTS_SPADD) {
                if (g_ts.sel.empty() || g.cur_map < 0) {
                    core::log_warn("Tileset: Fläche braucht eine gewählte Textur");
                    status_mode(L"Erst Textur wählen");
                    return 0;
                }
                if (!ts_same_map()) return 0;
                double xd, zd, wd, hd;
                if (!map_props_number(ts_text(IDTS_SPX), xd) || !map_props_number(ts_text(IDTS_SPZ), zd) ||
                    !map_props_number(ts_text(IDTS_SPW), wd) || !map_props_number(ts_text(IDTS_SPH), hd) ||
                    !world::terrain_valid_splat(xd, zd, wd, hd)) {
                    MessageBoxW(g_ts.win, L"Fläche: endliche Koordinaten bis ±1.000.000 und "
                                           L"Breite/Tiefe von 0,001 bis 1.000.000 eingeben.",
                                L"Terrain", MB_OK | MB_ICONWARNING);
                    return 0;
                }
                TerrainPreview candidate = terrain_preview_read(g.map_root);
                if (!candidate.ok()) {
                    MessageBoxW(g_ts.win, L"Terrain-Vorschau ungültig. Bitte zuerst die F10-Probleme prüfen.",
                                L"Terrain", MB_OK | MB_ICONWARNING); return 0;
                }
                const float x = static_cast<float>(xd), z = static_cast<float>(zd);
                const float w = static_cast<float>(wd), h = static_cast<float>(hd);
                candidate.splats.push_back(world::SplatRect{x, z, w, h, g_ts.sel});
                if (world::terrain_check_splats(candidate.plan, candidate.splats) != world::TerrainProblem::None) {
                    MessageBoxW(g_ts.win, L"Diese Fläche würde das Terrain-Budget überschreiten.",
                                L"Terrain", MB_OK | MB_ICONWARNING); return 0;
                }
                const std::string vorher = json_write(g.map_root);
                JsonValue* ter = writable_terrain();
                if (!ter || !preview_unique(*ter, "splats")) return 0;
                JsonValue* arr = ter->find("splats");
                if (arr && !arr->is_arr()) {
                    MessageBoxW(g_ts.win, L"terrain.splats ist keine Liste; die Altdaten bleiben erhalten.",
                                L"Terrain", MB_OK | MB_ICONWARNING);
                    return 0;
                }
                if (!arr) arr = &ter->set("splats", JsonValue::make_arr());
                push_undo_text("Bodenfläche gemalt", vorher);   // Z8: neue Fläche rückgängig
                JsonValue e = JsonValue::make_obj();
                e.set("tex", JsonValue::make_str(g_ts.sel));
                e.set("x", JsonValue::make_num(xd));
                e.set("z", JsonValue::make_num(zd));
                e.set("w", JsonValue::make_num(wd));
                e.set("h", JsonValue::make_num(hd));
                arr->arr.push_back(e);
                regen_terrain();
                ts_fill_splats();
                g.dirty = true;
                update_title();
                status_mode((L"Fläche: " + utf8_to_wide(g_ts.sel)).c_str());
                core::log_info("Tileset: Fläche hinzugefügt " + g_ts.sel +
                               " @ (" + std::to_string(x) + ", " + std::to_string(z) + ") " +
                               std::to_string(w) + "x" + std::to_string(h));
                return 0;
            }
            // Etappe 18d: markierte Fläche entfernen.
            if (id == IDTS_SPDEL) {
                if (!ts_same_map()) return 0;
                if (!g_ts.splat_indices_safe) {
                    MessageBoxW(g_ts.win, L"Die Flächenliste konnte nicht vollständig aufgebaut werden. "
                                           L"Löschen ist gesperrt; bitte F7 erneut öffnen.",
                                L"Terrain", MB_OK | MB_ICONWARNING);
                    return 0;
                }
                const int sel = static_cast<int>(SendMessageW(g_ts.splist, LB_GETCURSEL, 0, 0));
                const LRESULT original = sel < 0 ? LB_ERR :
                    SendMessageW(g_ts.splist, LB_GETITEMDATA, static_cast<WPARAM>(sel), 0);
                const SplatDeleteState state = splat_delete_state(g.map_root, static_cast<std::ptrdiff_t>(original));
                if (state == SplatDeleteState::Unavailable) {
                    core::log_warn("Tileset: keine eindeutige Fläche markiert");
                    status_mode(L"Keine eindeutige Fläche markiert");
                    return 0;
                }
                const bool needs_confirmation = state == SplatDeleteState::NeedsConfirmation;
                if (needs_confirmation && data_prompt(g_ts.win,
                    L"Dieser Eintrag enthält ungültige Altdaten. Wirklich vollständig löschen?", L"Terrain",
                    MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES) return 0;
                // Nach der modalen Rückfrage nur auf dem aktuellen Baum und
                // derselben Karten-/Projektgeneration arbeiten, nie mit einem
                // zuvor gehaltenen JSON-Zeiger.
                if (!ts_same_map() || splat_delete_state(g.map_root, static_cast<std::ptrdiff_t>(original)) != state ||
                    !splat_delete_apply(g.map_root, static_cast<std::ptrdiff_t>(original), needs_confirmation)) return 0;
                regen_terrain();
                ts_fill_splats();
                g.dirty = true;
                update_title();
                status_mode(L"Fläche entfernt");
                core::log_info("Tileset: Fläche entfernt (Index " + std::to_string(sel) + ")");
                return 0;
            }
            if (id == IDTS_EXPORT) {
                if (!ts_same_project()) return 0;
                std::string name = ts_text(IDTS_NAME);
                for (char& c : name) if (c == ' ') c = '_';
                if (name.empty()) {
                    name = "kachel_" + std::to_string(GetTickCount() % 10000);
                }
                if (!world::terrain_valid_texture_name(name)) {
                    MessageBoxW(g_ts.win, L"Der Texturname ist ungültig oder zu lang.",
                                L"Terrain", MB_OK | MB_ICONWARNING);
                    return 0;
                }
                if (g.renderer && g.renderer->texture_index(name) >= 0 && data_prompt(g_ts.win,
                        L"Dieser Name ist bereits geladen. Die Vorschau wird bis zum Projektwechsel ersetzt; "
                        L"vorhandene Dateien bleiben unverändert. Fortfahren?",
                        L"Kachel erzeugen", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return 0;
                if (!ts_same_project()) return 0;
                wchar_t wpat[32];
                GetDlgItemTextW(h, IDTS_PAT, wpat, 32);
                const std::vector<uint8_t> px = make_pattern_tile(
                    ts_text(IDTS_COLR), wide_to_utf8(wpat), ts_text(IDTS_COLR2));
                if (!g.renderer || g.renderer->add_texture(name, 64, 64, px.data()) < 0) {
                    MessageBoxW(g_ts.win, L"Die Kachel konnte nicht im Renderer angelegt werden.",
                                L"Terrain", MB_OK | MB_ICONERROR);
                    status_mode(L"Kachel nicht angelegt");
                    return 0;
                }
                g_ts.sel = name;
                ts_fill_list();
                InvalidateRect(g_ts.preview, nullptr, TRUE);
                if (g.cur_map >= 0) regen_terrain();
                core::log_info("Tileset: neue Kachel '" + name +
                               "' erzeugt (speichern mit 'Als Projekt-Textur speichern')");
                status_mode((L"Neue Kachel: " + utf8_to_wide(name)).c_str());
                return 0;
            }
            if (id == IDTS_SAVE) {
                if (!ts_same_project()) return 0;
                if (g_ts.sel.empty()) {
                    core::log_warn("Tileset: keine Textur gewählt");
                    return 0;
                }
                const std::string typed = ts_text(IDTS_NAME);
                const std::string selected = typed.empty() ? g_ts.sel : typed;
                const std::string filename = selected + ".rgba";
                if (!world::terrain_valid_texture_name(selected) || !texture_file_is_flat(filename)) {
                    MessageBoxW(g_ts.win, L"Bitte einen einfachen Dateinamen ohne Pfad, Geräte- oder Sonderzeichen eingeben.",
                                L"Terrain", MB_OK | MB_ICONWARNING);
                    return 0;
                }
                std::vector<uint8_t> px;
                int w = 0, h = 0;
                if (!g.renderer || !g.renderer->texture_rgba(selected, px, w, h)) {
                    core::log_error("Tileset: Pixel nicht abrufbar: " + selected);
                    return 0;
                }
                MaterialInfo m;
                m.name = selected;
                m.file = filename;
                m.source = "tileset";
                m.w = w;
                m.h = h;
                m.tile = 2.0;
                m.imported = true;
                const bool replace = mat_find(selected) != nullptr;
                if (replace && data_prompt(g_ts.win,
                        L"Das vorhandene Material erhält neue Bilddaten. Die alte RGBA-Datei bleibt erhalten. Fortfahren?",
                        L"Projekt-Textur speichern", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return 0;
                if (!ts_same_project()) return 0;
                const std::string data(reinterpret_cast<const char*>(px.data()), px.size());
                if (!mat_store_texture(m, data, replace)) {
                    data_prompt(g_ts.win, utf8_to_wide("Textur nicht gespeichert: " + g_material_error).c_str(),
                                L"Projekt-Textur", MB_OK | MB_ICONWARNING);
                    status_mode(L"Kachel nicht gespeichert");
                    return 0;
                }
                g_ts.sel = selected;
                ts_fill_list();
                InvalidateRect(g_ts.preview, nullptr, TRUE);
                if (g.cur_map >= 0) regen_terrain();
                core::log_info("Tileset: Kachel als Projekt-Textur gespeichert: " + m.name);
                status_mode(L"Kachel als Projekt-Textur gespeichert");
                return 0;
            }
            if (id == IDTS_CLOSE) {
                DestroyWindow(h);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            if (g_ts.win == h) {
                g_ts.win = nullptr;
                g_ts.list = nullptr;
                g_ts.preview = nullptr;
                g_ts.splist = nullptr;
                g_ts.view.ready = false;
                g_ts.view.controls.clear();
            }
            return 0;
        case WM_NCDESTROY:
            // Erst jetzt nutzt kein Kind die eigene Schrift mehr (wie F6/F9).
            // Nur das Dialogfenster gibt sie frei: das Vorschau-Kind teilt sich
            // die Klasse und wird VOR dem Elternfenster zerstört. Die ID ist
            // dabei stabil, g_ts.preview ist es nach WM_DESTROY nicht mehr.
            if (GetDlgCtrlID(h) != IDTS_PREVIEW) event_view_dispose(g_ts.view);
            break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void open_tileset_dialog() {
    if (g_ts.win) { SetForegroundWindow(g_ts.win); return; }

    WNDCLASSW wc{};
    wc.lpfnWndProc = tileset_dlg_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorTileDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    // B5: Rand-Resize und Fenster-Scrollleisten wie bei F6/F9. Die Leisten kosten
    // Platz, den AdjustWindowRectEx nicht mitrechnet — sonst fehlen rechts unten
    // genau die Knöpfe, die man erreichen will.
    RECT mr;
    GetWindowRect(g.main, &mr);
    EventLayoutRect owner{ mr.left, mr.top, mr.right, mr.bottom };
    EventLayoutRect work = owner;
    HMONITOR monitor = MonitorFromWindow(g.main, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{ sizeof(mi), {}, {}, 0 };
    if (monitor && GetMonitorInfoW(monitor, &mi))
        work = { mi.rcWork.left, mi.rcWork.top, mi.rcWork.right, mi.rcWork.bottom };
    const DWORD ts_style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME |
                           WS_MAXIMIZEBOX | WS_VSCROLL | WS_HSCROLL;
    const unsigned dpi = ui_dpi();
    const int scroll_w = GetSystemMetricsForDpi(SM_CXVSCROLL, dpi);
    const int scroll_h = GetSystemMetricsForDpi(SM_CYHSCROLL, dpi);
    const EventLayoutRect fit = event_layout_center(work, owner,
        ui_px(TILESET_CLIENT_WIDTH) + scroll_w, ui_px(TILESET_CLIENT_HEIGHT) + scroll_h);
    g_ts.win = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RuneEditorTileDlg",
                               L"Tileset-Editor",
                               ts_style,
                               fit.left, fit.top, fit.right - fit.left, fit.bottom - fit.top,
                               g.main, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!g_ts.win) return;
    event_view_init(g_ts.view, dpi, ui_dialog_font());
    g_ts.view.content_width = TILESET_CLIENT_WIDTH;
    g_ts.view.content_height = TILESET_CLIENT_HEIGHT;
    g_ts.view.ready = true;
    g_ts.project = g.project_dir;
    g_ts.project_epoch = g.project_epoch;
    g_ts.map_epoch = g.map_epoch;
    g_ts.map_file = g.cur_map >= 0 && static_cast<size_t>(g.cur_map) < g.map_files.size()
        ? g.map_files[static_cast<size_t>(g.cur_map)] : std::string();
    g_ts.sel.clear();

    // B5: event_view_add legt das Kind an UND merkt seine 96-DPI-Position,
    // damit Scrollen, Rand-Resize und DPI-Wechsel alle Kinder mitnehmen.
    auto ts = [&](const wchar_t* cls, const wchar_t* text, DWORD style,
                  int x, int y, int w, int h, int id) {
        return event_view_add(g_ts.view, g_ts.win, cls, text, style, x, y, w, h, id);
    };

    // Linke Spalte: Texturenliste.
    ts(L"Static", L"Boden-Texturen:", 0, 12, 12, 100, 20, 0);
    g_ts.list = ts(L"ListBox", nullptr,
                   LBS_NOTIFY | WS_BORDER | LBS_HASSTRINGS | WS_VSCROLL,
                   12, 36, 180, 380, IDTS_LIST);
    // Aktuell in der Karte eingestellte Boden-Textur vorwählen.
    {
        const JsonValue* ter = g.map_root.find("terrain");
        const JsonValue* tx = ter && ter->is_obj() ? ter->find("texture") : nullptr;
        const std::string cur = !tx || tx->is_null() ? "gras"
            : tx->is_str() && world::terrain_valid_texture_name(tx->str) ? tx->str : std::string();
        if (!cur.empty()) g_ts.sel = cur;
    }
    ts_fill_list();
    g_ts.texture_before = g_ts.sel;

    // Rechte Spalte: Vorschau + Kachelgrösse + Eigene Kachel + Buttons.
    // Vorschau als eigenes Fenster der Tileset-Klasse (WM_PAINT landet so
    // in unserer Proc; ein Static-Kind würde selbst zeichnen).
    g_ts.preview = ts(L"RuneEditorTileDlg", nullptr, 0, 205, 36, 180, 180, IDTS_PREVIEW);

    ts(L"Static", L"Kachelgröße (m):", 0, 205, 232, 120, 20, 0);
    HWND tile_edit = ts(L"Edit", L"2.0", WS_BORDER | ES_LEFT, 330, 228, 44, 24, IDTS_TILE);
    const JsonValue* tile_terrain = g.map_root.find("terrain");
    const JsonValue* old_tile = tile_terrain && tile_terrain->is_obj() ? tile_terrain->find("tile") : nullptr;
    SetWindowTextW(tile_edit, utf8_to_wide(map_props_number_display(old_tile, 2.0)).c_str());
    g_ts.tile_before = ts_text(IDTS_TILE);

    ts(L"Static", L"Eigene Kachel:", 0, 205, 262, 100, 20, 0);
    ts(L"Static", L"Farbe:", 0, 205, 288, 60, 20, 0);
    ts(L"Edit", L"88B055", WS_BORDER | ES_LEFT, 260, 284, 70, 24, IDTS_COLR);
    ts(L"Static", L"Zweitfarbe:", 0, 205, 316, 100, 20, 0);
    ts(L"Edit", L"6A8A3F", WS_BORDER | ES_LEFT, 260, 312, 70, 24, IDTS_COLR2);
    HWND cb_pat = ts(L"ComboBox", nullptr, CBS_DROPDOWNLIST | WS_VSCROLL,
                     205, 344, 126, 100, IDTS_PAT);
    for (const wchar_t* p : { L"kein", L"punkte", L"streifen", L"rauschen" }) {
        SendMessageW(cb_pat, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(p));
    }
    SendMessageW(cb_pat, CB_SETCURSEL, 0, 0);
    ts(L"Static", L"Name:", 0, 340, 316, 60, 20, 0);
    ts(L"Edit", L"meine_kachel", WS_BORDER | ES_LEFT, 340, 342, 120, 24, IDTS_NAME);
    ts(L"Button", L"Kachel erzeugen", BS_PUSHBUTTON, 205, 376, 120, 26, IDTS_EXPORT);
    ts(L"Button", L"Als Projekt-Textur speichern", BS_PUSHBUTTON, 335, 376, 190, 26, IDTS_SAVE);
    ts(L"Button", L"Übernehmen (Karte)", BS_DEFPUSHBUTTON, 205, 410, 150, 28, IDTS_APPLY);
    ts(L"Button", L"Schließen", BS_PUSHBUTTON, 375, 410, 100, 28, IDTS_CLOSE);

    // Etappe 18d: rechte Spalte - Boden-Flächen (Splats).
    ts(L"Static", L"Boden-Flächen:", 0, 540, 12, 110, 20, 0);
    g_ts.splist = ts(L"ListBox", nullptr,
                     LBS_NOTIFY | WS_BORDER | LBS_HASSTRINGS | WS_VSCROLL,
                     540, 36, 160, 240, IDTS_SPLIST);
    ts_fill_splats();

    ts(L"Static", L"Fläche hinzufügen (m):", 0, 540, 284, 160, 20, 0);
    ts(L"Static", L"X:", 0, 540, 306, 16, 20, 0);
    ts(L"Edit", L"-30", WS_BORDER | ES_LEFT, 556, 302, 40, 24, IDTS_SPX);
    ts(L"Static", L"Z:", 0, 604, 306, 16, 20, 0);
    ts(L"Edit", L"-30", WS_BORDER | ES_LEFT, 620, 302, 40, 24, IDTS_SPZ);
    ts(L"Static", L"B:", 0, 540, 336, 16, 20, 0);
    ts(L"Edit", L"60", WS_BORDER | ES_LEFT, 556, 332, 40, 24, IDTS_SPW);
    ts(L"Static", L"T:", 0, 604, 336, 16, 20, 0);
    ts(L"Edit", L"40", WS_BORDER | ES_LEFT, 620, 332, 40, 24, IDTS_SPH);
    ts(L"Button", L"Hinzufügen", BS_PUSHBUTTON, 540, 366, 120, 26, IDTS_SPADD);
    ts(L"Button", L"Entfernen", BS_PUSHBUTTON, 540, 394, 120, 26, IDTS_SPDEL);

    // B7: XP-Rasterspalte rechts - Grafikvorschau im 8-Spalten-Raster,
    // Kachelgröße, Terrain-Tag je Kachel und weiche Boden-Übergänge.
    ts_grid_read();
    ts(L"Static", L"XP-Tileset (8 Spalten):", 0, 716, 12, 200, 20, 0);
    ts(L"Button", L"Tileset-Bild wählen...", BS_PUSHBUTTON, 716, 34, 160, 24, IDTS_GRID_PICK);
    g_ts.grid = ts(L"RuneEditorTileDlg", nullptr, 0, 716, 62, 272, 224, IDTS_GRID);
    g_ts.grid_info = ts(L"Static", nullptr, 0, 716, 290, 272, 32, IDTS_GRID_INFO);
    ts(L"Static", L"Kachel (px):", 0, 716, 326, 70, 20, 0);
    g_ts.grid_size = ts(L"ComboBox", nullptr, CBS_DROPDOWNLIST | WS_VSCROLL,
                        790, 322, 60, 120, IDTS_GRID_SIZE);
    for (const wchar_t* px : { L"32", L"48", L"64" })
        SendMessageW(g_ts.grid_size, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(px));
    SendMessageW(g_ts.grid_size, CB_SETCURSEL,
                 g_ts.grid_tile_size == 48 ? 1 : (g_ts.grid_tile_size == 64 ? 2 : 0), 0);
    ts(L"Static", L"Terrain-Tag:", 0, 858, 326, 76, 20, 0);
    g_ts.grid_tag = ts(L"ComboBox", nullptr, CBS_DROPDOWNLIST | WS_VSCROLL,
                       936, 322, 52, 160, IDTS_GRID_TAG);
    for (int tag = 0; tag < TILESET_TERRAIN_TAGS; ++tag) {
        const std::wstring ziffer = std::to_wstring(tag);
        SendMessageW(g_ts.grid_tag, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(ziffer.c_str()));
    }
    SendMessageW(g_ts.grid_tag, CB_SETCURSEL, 0, 0);
    ts(L"Button", L"Tag setzen", BS_PUSHBUTTON, 716, 350, 100, 24, IDTS_GRID_SET);
    ts(L"Button", L"Tileset speichern", BS_PUSHBUTTON, 824, 350, 164, 24, IDTS_GRID_SAVE);
    ts(L"Static", L"Übergang (m):", 0, 716, 384, 84, 20, 0);
    HWND blend_edit = ts(L"Edit", L"0.75", WS_BORDER | ES_LEFT, 802, 380, 50, 24, IDTS_BLEND);
    {
        const JsonValue* ter = g.map_root.find("terrain");
        const JsonValue* alt_blend = ter && ter->is_obj() ? ter->find("blend") : nullptr;
        const double wert = alt_blend && alt_blend->is_num() && std::isfinite(alt_blend->number())
            ? alt_blend->number() : static_cast<double>(world::TERRAIN_BLEND_DEFAULT);
        SetWindowTextW(blend_edit, utf8_to_wide(map_props_number_display(alt_blend, wert)).c_str());
        g_ts.blend_before = ts_text(IDTS_BLEND);
    }
    ts(L"Static", L"0 = harte Kanten", 0, 858, 384, 130, 20, 0);
    ts_grid_info();

    event_view_update(g_ts.view, g_ts.win);   // B5: Scrollleisten stellen
    tooltip_attach(g_ts.win);                 // B9: kurze Erklärungen am Control
    ShowWindow(g_ts.win, SW_SHOW);
    core::log_info("Tileset-Editor geöffnet (" +
                   std::to_string(g_ts.names.size()) + " Texturen)");
}

// ------------------------------------------------------------
//  Etappe 18b: Projekt-Auswahl
//
//  Der Editor war bisher fest auf "dorf" eingestellt. Jetzt: Menü
//  "Projekt wechseln..." (Dialog mit Liste + Neuanlegen), CLI-Schalter
//  --project <name> und Merker log/last_project.txt (beim Start
//  automatisch laden, wenn vorhanden und gültig).
// ------------------------------------------------------------

// Alle Projekte unter <root>/projekte/ (Verzeichnisse mit data/system.json).
std::vector<std::string> scan_projects() {
    return project_names_on_disk(g.root);
}

// Ordnername für neue Projekte - spiegelt Ruby Project.slug (Y4):
// klein, äöüß -> aous, andere Zeichen -> _, max. 32, sonst "projekt".
static std::string project_slug(const std::string& name) {
    std::string out;
    bool sep = false;
    for (size_t i = 0; i < name.size(); ) {
        unsigned char c = static_cast<unsigned char>(name[i]);
        if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c - 'A' + 'a');
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            if (sep && !out.empty()) out.push_back('_');
            sep = false;
            out.push_back(static_cast<char>(c));
            ++i;
        } else if (c == 0xC3 && i + 1 < name.size()) {
            // Ruby s.tr('äöüß', 'aous'): ä=C3A4 ö=C3B6 ü=C3BC ß=C39F
            const unsigned char d = static_cast<unsigned char>(name[i + 1]);
            char mapped = 0;
            if (d == 0xA4) mapped = 'a';
            else if (d == 0xB6) mapped = 'o';
            else if (d == 0xBC) mapped = 'u';
            else if (d == 0x9F) mapped = 's';
            if (mapped) {
                if (sep && !out.empty()) out.push_back('_');
                sep = false;
                out.push_back(mapped);
                i += 2;
                continue;
            }
            sep = true;   // fremdes C3-Zeichen wird zum Trenner (wie Ruby)
            ++i;
        } else {
            sep = true;
            ++i;
        }
    }
    if (out.empty()) return "projekt";
    if (out.size() > 32) out.resize(32);
    return out;
}

// Etappe 28: XP-Defaultscripts aus <root>\XP-Defaultscript\NNN - Name.rb
// als Scriptliste. Fehlender Ordner oder unlesbare Dateien: Eintrag fehlt,
// das Projekt wird trotzdem angelegt (Log-Hinweis).
JsonValue xp_default_script_list() {
    JsonValue list = JsonValue::make_arr();
    std::wstring pattern;
    if (!file_path_to_wide(g.root + "\\XP-Defaultscript\\*.rb", pattern)) return list;
    std::vector<std::string> files;
    WIN32_FIND_DATAW fd{};
    HANDLE find = FindFirstFileW(pattern.c_str(), &fd);
    if (find == INVALID_HANDLE_VALUE) {
        core::log_warn("XP-Defaultscript-Ordner fehlt: neue Scriptliste bleibt leer");
        return list;
    }
    do {
        std::string name;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && core::win_path::to_utf8(fd.cFileName, name) &&
            xp_default_number(name) >= 0)
            files.push_back(name);
    } while (FindNextFileW(find, &fd));
    FindClose(find);
    std::sort(files.begin(), files.end());
    for (const std::string& file : files) {
        std::string code;
        if (!read_file(g.root + "\\XP-Defaultscript\\" + file, code)) {
            core::log_warn("XP-Defaultscript nicht lesbar: " + file);
            continue;
        }
        list.arr.push_back(xp_default_entry(file, std::move(code)));
    }
    return list;
}

// Neues Projekt anlegen: Verzeichnis-Gerüst + system.json + leere Startkarte
// welt01 (Y4, spiegelt Project.create) + Mini-Datenbank mit Start-Held/Item
// (Y3). Rückgabe: der Ordnername (ggf. mit _2-Uniquifier), "" bei Fehler.
std::string create_project(const std::string& name) {
    if (name.empty()) return "";
    const std::string slug = project_slug(name);
    std::string folder = slug;
    const std::vector<std::string> taken = project_names_on_disk(g.root);
    if (std::find(taken.begin(), taken.end(), folder) != taken.end()) {
        folder.clear();
        for (int n = 2; n < 10000 && folder.empty(); ++n) {
            const std::string cand = slug + "_" + std::to_string(n);
            if (std::find(taken.begin(), taken.end(), cand) == taken.end())
                folder = cand;
        }
        if (folder.empty()) {
            core::log_error("Kein freier Projektordner für: " + name);
            return "";
        }
    }
    const std::string base = g.root + "\\projekte\\" + folder;
    // CREATE_DIRECTORY ist exklusiv: ein inzwischen angelegtes Projekt
    // niemals mit den folgenden Dateien überschreiben.
    if (!core::win_path::create_directory(base)) {
        core::log_error("Projektordner existiert bereits oder ist nicht anlegbar: " + folder);
        return "";
    }
    if (!core::win_path::create_directory(base + "\\data") ||
        !core::win_path::create_directory(base + "\\data\\maps") ||
        !core::win_path::create_directory(base + "\\saves")) {
        core::log_error("Projektgerüst unvollständig; bitte prüfen: " + folder);
        return ""; // nur die eigene, möglicherweise unvollständige Anlage bleibt zurück
    }

    // system.json: Anzeigename = getippter Titel, Startkarte = welt01 (Y4).
    JsonValue sys = JsonValue::make_obj();
    sys.set("name", JsonValue::make_str(name));
    JsonValue start = JsonValue::make_obj();
    start.set("map", JsonValue::make_str("welt01"));
    start.set("x", JsonValue::make_num(0.0, false));
    start.set("z", JsonValue::make_num(0.0, false));
    start.set("yaw", JsonValue::make_num(3.14159, false));
    sys.set("start", start);
    sys.set("switches", JsonValue::make_obj());
    sys.set("variables", JsonValue::make_obj());
    if (!write_file(base + "\\data\\system.json", json_write(sys))) {
        core::log_error("system.json nicht schreibbar: " + folder);
        return "";
    }

    // leere scripts.json (Ruby-Project.create braucht keine; der Editor
    // erwartet sie für den Script-Editor).
    // Etappe 28: alle XP-Defaultscripts in Nummernreihenfolge vorbelegen,
    // damit F11 sie wie im RPG Maker XP zeigt (Laufzeit: Namensraum XP).
    JsonValue scripts = JsonValue::make_obj();
    scripts.set("scripts", xp_default_script_list());
    write_file(base + "\\data\\scripts.json", json_write(scripts));

    // Y3: Mini-Datenbank mit Start-Held und Start-Item (wie Project.create);
    // leere actors/items-Arrays ließen die Party leer und sagten jeden
    // Kampf mit "keine Helden" ab.
    JsonValue db = JsonValue::make_obj();
    db.set("gold", JsonValue::make_num(0, true));
    JsonValue actor = JsonValue::make_obj();
    actor.set("id", JsonValue::make_str("held"));
    actor.set("name", JsonValue::make_str("Held"));
    actor.set("class", JsonValue::make_str("Abenteurer"));
    actor.set("level", JsonValue::make_num(1, true));
    actor.set("hp", JsonValue::make_num(100, true));
    actor.set("mp", JsonValue::make_num(20, true));
    actor.set("atk", JsonValue::make_num(10, true));
    actor.set("def", JsonValue::make_num(8, true));
    actor.set("spi", JsonValue::make_num(8, true));
    actor.set("agi", JsonValue::make_num(8, true));
    actor.set("exp", JsonValue::make_num(0, true));
    JsonValue actors = JsonValue::make_arr();
    actors.arr.push_back(std::move(actor));
    db.set("actors", std::move(actors));
    JsonValue item = JsonValue::make_obj();
    item.set("id", JsonValue::make_str("heiltrank"));
    item.set("name", JsonValue::make_str("Heiltrank"));
    item.set("kind", JsonValue::make_str("heal"));
    item.set("power", JsonValue::make_num(40, true));
    item.set("price", JsonValue::make_num(25, true));
    item.set("start", JsonValue::make_num(1, true));
    item.set("desc", JsonValue::make_str("Heilt 40 HP eines Helden."));
    JsonValue items = JsonValue::make_arr();
    items.arr.push_back(std::move(item));
    db.set("items", std::move(items));
    db.set("enemies", JsonValue::make_arr());
    db.set("troops", JsonValue::make_arr());
    write_file(base + "\\data\\database.json", json_write(db));

    // Startkarte welt01 (wie "Neue Karte", flach, 240x240) - die ID folgt
    // XP (MAP001-Style), nicht mehr dem Projektnamen (Y4).
    JsonValue map = JsonValue::make_obj();
    map.set("name", JsonValue::make_str("Neue Welt"));
    JsonValue ter = JsonValue::make_obj();
    ter.set("width", JsonValue::make_num(240.0, false));
    ter.set("height", JsonValue::make_num(240.0, false));
    ter.set("resolution", JsonValue::make_num(192, true));
    ter.set("seed", JsonValue::make_num(7, true));
    ter.set("amplitude", JsonValue::make_num(0.0, false));
    map.set("terrain", ter);
    map.set("objects", JsonValue::make_arr());
    map.set("events", JsonValue::make_arr());
    JsonValue ms = JsonValue::make_obj();
    ms.set("x", JsonValue::make_num(0.0, false));
    ms.set("z", JsonValue::make_num(0.0, false));
    map.set("start", ms);
    JsonValue fog = JsonValue::make_obj();
    fog.set("on", JsonValue::make_bool(false));
    fog.set("far", JsonValue::make_num(180.0, false));
    fog.set("color", JsonValue::make_num(0xBFD8EC, true));
    map.set("fog", fog);
    JsonValue pan = JsonValue::make_obj();
    pan.set("color", JsonValue::make_num(0x3D6FB5, true));
    map.set("panorama", pan);
    map.set("note", JsonValue::make_str(""));
    map.set("weather", JsonValue::make_obj());
    if (!write_file(base + "\\data\\maps\\welt01.json", json_write(map))) {
        core::log_error("Startkarte nicht schreibbar: " + folder);
        return "";
    }
    core::log_info("Neues Projekt angelegt: " + folder);
    return folder;
}

// Auf ein Projekt umschalten (Karten/Texturen/Menüs/Listen komplett neu).
bool switch_project(const std::string& name, bool departure_checked) {
    // F9 hält eine eigene Kopie der Datenbank. Ein Projektwechsel bei
    // offenem F9 würde diese sonst unter dem Pfad des neuen Projekts speichern.
    if (database_editor_open()) return false;
    std::wstring project_component;
    if (!core::win_path::to_wide(name, project_component) || !assets::component(project_component)) {
        core::log_error("Ungültiger Projektname: " + name);
        return false;
    }
    const std::string data = g.root + "\\projekte\\" + name + "\\data";
    if (!core::win_path::path_exists(data + "\\system.json")) {
        core::log_error("Projekt nicht gefunden: " + name);
        return false;
    }
    if (name == g.project_name && g.cur_map >= 0) return true;
    if (!departure_checked && g.cur_map >= 0 && !prepare_map_departure()) return false;
    // F11 hält einen eigenen Projektentwurf; niemals in das nächste Projekt
    // wechseln oder den alten Pfad verlieren, ohne ihn zu klären.
    if (!script_request_close()) return false;
    cancel_object_drag();
    // Offene Dialoge schliessen (Zeiger werden ungültig).
    if (g.props_dlg) { DestroyWindow(g.props_dlg); g.props_dlg = nullptr; }
    close_event_editor();
    close_material_dialog(); // kein alter F3-Entwurf im neuen Projekt

    g.project_dir = data;
    g.project_name = name;
    ++g.project_epoch;
    ++g.map_epoch;
    g.dirty = false;
    g.sel_obj = -1;
    g.marker_selection = {};
    g.project_start_visible = false;
    undo_history_clear(g.undo);
    undo_history_refresh();   // B9: offenes Verlaufs-Fenster zeigt keine alte Karte

    // Objekt-/Eigenschaftsfelder, Dateischnappschuss und Terrain leeren.
    g.objects = nullptr;
    g.map_root = JsonValue{};
    g.map_disk_present = false;
    g.map_disk_text.clear();
    g.cur_map = -1;
    g.terrain_error.clear();
    g.terrain_warning.clear();
    g.terrain_memory_error = false;
    g.terrain_field_warning = false;
    g.atmosphere_warning = false;
    g.terrain->clear();
    g.renderer->clear_terrain();

    // Vor dem Laden alle alten Projekt-Slots und den Atlas freigeben;
    // eingebaute Texturen (auch bei gleichnamigen Overrides) bleiben erhalten.
    g.renderer->begin_project_textures();
    g_materials.clear();
    mat_load();

    scan_maps();
    rebuild_map_menu();
    if (!g.map_files.empty()) {
        load_map(0);
    } else {
        core::log_warn("Projekt ohne Karten: " + name);
    }
    sync_object_list();
    sync_property_fields();
    update_title();

    // Merker für den nächsten Start schreiben.
    write_file(g.root + "\\log\\last_project.txt", name);
    settings_note_project(name);   // B9: Verlauf in editor_settings.json
    core::log_info("Projekt gewechselt: " + name + " (" +
                   std::to_string(g.map_files.size()) + " Karten)");
    return true;
}

// Der Projekt-Dialog: Liste der Projekte + Neu-Textfeld + Buttons.
enum {
    IDPR_LIST  = 4201,
    IDPR_NEW   = 4202,
    IDPR_OPEN  = 4203,
    IDPR_CREATE = 4204,
    IDPR_CLOSE = 4205,
};

struct ProjectDlgState {
    HWND win = nullptr;
    HWND list = nullptr;
    HWND ed_new = nullptr;
};
static ProjectDlgState g_prj;

LRESULT CALLBACK project_dlg_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    // Bereits gepostete Befehle werden auch an deaktivierte Fenster zugestellt.
    if (g.data_prompt_active && (msg == WM_COMMAND || msg == WM_CLOSE)) return 0;
    switch (msg) {
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            const int code = HIWORD(wp);
            const bool project_action = id == IDPR_OPEN || id == IDPR_CREATE ||
                                        (id == IDPR_LIST && code == LBN_DBLCLK);
            if (project_action && g.props_dlg) {
                MessageBoxW(h, L"Bitte zuerst den Karten-Dialog bestätigen oder abbrechen.",
                            L"Projekt wechseln", MB_OK | MB_ICONINFORMATION);
                SetForegroundWindow(g.props_dlg);
                return 0;
            }
            if (project_action && database_editor_open()) {
                MessageBoxW(h, L"Bitte zuerst die Datenbank speichern und schließen.",
                            L"Projekt wechseln", MB_OK | MB_ICONINFORMATION);
                return 0;
            }
            if (id == IDPR_OPEN || (id == IDPR_LIST && code == LBN_DBLCLK)) {
                const int sel = static_cast<int>(SendMessageW(g_prj.list, LB_GETCURSEL, 0, 0));
                if (sel >= 0) {
                    // Von außen angelegte Namen können länger als 127
                    // Zeichen sein; vollständig und ohne Ersatzzeichen holen.
                    std::string name;
                    if (!listbox_text_utf8(g_prj.list, sel, name) || name.empty()) return 0;
                    if (switch_project(name)) {
                        DestroyWindow(h);
                        status_mode((L"Projekt: " + utf8_to_wide(name)).c_str());
                    } else {
                        status_mode(L"Projektwechsel abgebrochen oder fehlgeschlagen");
                    }
                }
                return 0;
            }
            if (id == IDPR_CREATE) {
                wchar_t wbuf[128];
                GetDlgItemTextW(g_prj.win, IDPR_NEW, wbuf, 128);
                const std::string name = wide_to_utf8(wbuf);
                if (name.empty()) { MessageBoxW(h, L"Bitte einen Namen eingeben.",
                                               L"Neues Projekt", MB_OK); return 0; }
                if (g.cur_map >= 0 && !prepare_map_departure()) return 0;
                const std::string folder = create_project(name);
                if (!folder.empty()) {
                    if (switch_project(folder, true)) {
                        DestroyWindow(h);
                        status_mode((L"Neues Projekt: " + utf8_to_wide(name)).c_str());
                    } else {
                        MessageBoxW(h, L"Projekt wurde angelegt, konnte aber nicht geöffnet werden.",
                                    L"Neues Projekt", MB_OK | MB_ICONWARNING);
                    }
                } else {
                    MessageBoxW(h, L"Projekt konnte nicht angelegt werden (Ordner\n"
                                   L"bereits vorhanden oder nicht anlegbar?).",
                                L"Neues Projekt", MB_OK);
                }
                return 0;
            }
            if (id == IDPR_CLOSE) {
                DestroyWindow(h);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            g_prj.win = nullptr;
            g_prj.list = nullptr;
            g_prj.ed_new = nullptr;
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// Kleine Helfer: Controls direkt auf dem Projekt-Dialog anlegen -
// unabhängig vom globalen g_dlg (das gehört zu einem evtl. offenen
// Karten-Dialog).
HWND prj_control(const wchar_t* cls, const wchar_t* text, DWORD style,
                 int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                             ui_px(x), ui_px(y), ui_px(w), ui_px(h), g_prj.win,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui_dialog_font()), TRUE);
    return c;
}

void prj_label(const wchar_t* text, int x, int y, int w) {
    prj_control(L"Static", text, 0, x, y, w, 20, 0);
}

void open_project_dialog() {
    if (g_prj.win) { SetForegroundWindow(g_prj.win); return; }   // schon offen

    WNDCLASSW wc{};
    wc.lpfnWndProc = project_dlg_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorProjectDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    const DWORD prj_style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    int W = 0, H = 0;
    dialog_client_to_outer(prj_style, WS_EX_DLGMODALFRAME, ui_dpi(),
                           dialog_scale(360, ui_dpi()), dialog_scale(420, ui_dpi()),
                           W, H);
    RECT mr;
    GetWindowRect(g.main, &mr);
    g_prj.win = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RuneEditorProjectDlg",
                                L"Projekt wechseln", prj_style,
                                mr.left + ui_px(240), mr.top + ui_px(100), W, H,
                                g.main, nullptr, GetModuleHandleW(nullptr), nullptr);

    prj_label(L"Projekt öffnen (Doppelklick):", 16, 14, 240);
    g_prj.list = prj_control(L"ListBox", nullptr,
                             LBS_NOTIFY | WS_BORDER | LBS_HASSTRINGS | WS_VSCROLL,
                             16, 38, 324, 200, IDPR_LIST);
    for (const std::string& p : scan_projects()) {
        SendMessageW(g_prj.list, LB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(utf8_to_wide(p).c_str()));
    }

    prj_label(L"Neues Projekt:", 16, 260, 140);
    g_prj.ed_new = prj_control(L"Edit", nullptr, WS_BORDER | ES_LEFT,
                               130, 256, 210, 24, IDPR_NEW);

    prj_control(L"Button", L"Öffnen", BS_DEFPUSHBUTTON,   16, 300, 100, 30, IDPR_OPEN);
    prj_control(L"Button", L"Anlegen", BS_PUSHBUTTON,     130, 300, 100, 30, IDPR_CREATE);
    prj_control(L"Button", L"Schließen", BS_PUSHBUTTON,  240, 300, 100, 30, IDPR_CLOSE);

    prj_control(L"Static",
                L"Hinweis: Der Editor startet mit dem zuletzt geöffneten Projekt.",
                0, 16, 344, 330, 38, 0);

    tooltip_attach(g_prj.win);   // B9
    ShowWindow(g_prj.win, SW_SHOW);
    SetFocus(g_prj.list);
}

// Karten-ID einer Kartendatei (Dateiname ohne ".json").
static std::string map_file_id(const std::string& file) {
    return file.size() > 5 ? file.substr(0, file.size() - 5) : file;
}

// Z8/B3: Karten-Hierarchie speichern - "map_tree": { "<karten-id>": tiefe } und
// "map_order": [ "<karten-id>", ... ] in system.json. Die Tiefen UND die
// Reihenfolge gehören zum Projekt (Drag&Drop-Umhängen bleibt so erhalten).
// Geschrieben wird über dieselbe Dateitransaktion wie der Spielerstart:
// beobachten, prüfen, schreiben, Konflikt melden - fremde Felder bleiben erhalten.
bool map_tree_save() {
    if (g.project_name.empty()) return false;
    DocumentStore store;
    DocumentSnapshot snapshot;
    DocumentRecovery recovery;
    assets::Result result = store.open(g.root, g.project_name, false, "system.json");
    if (result == assets::Result::Ok) result = store.observe(snapshot);
    if (result == assets::Result::Ok && !snapshot.present) result = assets::Result::Missing;
    if (result != assets::Result::Ok) {
        document_result_notice(g.main, L"Kartenbaum nicht gespeichert", result, recovery, g.project_dir);
        return false;
    }
    JsonValue system;
    if (!project_start_parse(snapshot.bytes, system)) {
        data_prompt(g.main, L"system.json ist nicht als gültiges Projektobjekt lesbar. "
                            L"Der Kartenbaum bleibt unverändert.",
                    L"Kartenbaum", MB_OK | MB_ICONERROR);
        return false;
    }
    // B3: Das Dokument liefert Reihenfolge und Tiefen INCLUDING Gruppen.
    // Ohne Gruppen ist das bytegleich zum bisherigen Stand (nur Karten-IDs).
    JsonValue tree = JsonValue::make_obj();
    JsonValue order = JsonValue::make_arr();
    for (const auto& paar : g.map_doc.depths()) {
        tree.set(paar.first, JsonValue::make_num(paar.second, true));
        order.arr.push_back(JsonValue::make_str(paar.first));
    }
    JsonValue groups = JsonValue::make_arr();
    for (const MapTreeGroup& gruppe : g.map_doc.groups) {
        JsonValue e = JsonValue::make_obj();
        e.set("id", JsonValue::make_str(gruppe.id));
        e.set("name", JsonValue::make_str(gruppe.name));
        groups.arr.push_back(std::move(e));
    }
    system.set("map_groups", std::move(groups));
    JsonValue icons = JsonValue::make_obj();
    for (const auto& paar : g.map_doc.live_icons())
        icons.set(paar.first, JsonValue::make_num(paar.second, true));
    system.set("map_icons", std::move(icons));
    system.set("map_tree", std::move(tree));
    // B3: Reihenfolge mitspeichern, damit Drag&Drop-Umhängen einen Neustart
    // übersteht (map_tree hält nur Tiefen; die Ordnung steht in map_order).
    system.set("map_order", std::move(order));
    result = store.save(snapshot, json_write(system), recovery);
    if (result != assets::Result::Ok) {
        document_result_notice(g.main, L"Kartenbaum nicht gespeichert", result, recovery, g.project_dir);
        return false;
    }
    core::log_info("Kartenbaum gespeichert (" + std::to_string(g.map_files.size()) + " Karten)");
    return true;
}

void scan_maps() {
    g.map_files = map_files_on_disk(g.project_dir);
    g.map_names.clear();
    for (const std::string& file : g.map_files) {
        // Anzeigename: "name"-Feld, sonst UTF-8-Dateiname
        std::string text;
        std::string name = file.substr(0, file.size() - 5);
        if (read_file(g.project_dir + "\\maps\\" + file, text)) {
            try {
                const JsonValue parsed = json_parse(text);
                const JsonValue* n = parsed.find("name");
                if (n && n->is_str()) name = n->str;
            } catch (...) {
                // defekte Karte: Dateiname bleibt
            }
        }
        g.map_names.push_back(name);
    }

    // Z8: Einrücktiefen aus dem Projekt ("map_tree"); unbekannte Karten stehen
    // auf Stufe 0. Danach normalisieren: die erste Karte bleibt auf 0 und
    // keine Karte steht tiefer als eine Stufe unter ihrer Vorgängerin -
    // sonst gäbe es Knoten ohne Elternteil.
    g.map_depth.assign(g.map_files.size(), 0);
    std::string system_text;
    JsonValue system;
    if (read_file(g.project_dir + "\\system.json", system_text)) {
        try { system = json_parse(system_text); } catch (...) { system = JsonValue{}; }
    }
    // B3: gespeicherte Reihenfolge (map_order) anwenden, damit Drag&Drop-Umhängen
    // einen Neustart übersteht. Dateiliste und Namen wandern gemeinsam; neue
    // Karten (nicht in map_order) bleiben in Dateilisten-Reihenfolge am Ende.
    const JsonValue* order = system.find("map_order");
    if (order && order->is_arr() && !order->arr.empty()) {
        std::vector<std::string> ids, want;
        ids.reserve(g.map_files.size());
        for (const std::string& f : g.map_files) ids.push_back(map_file_id(f));
        for (const JsonValue& e : order->arr) if (e.is_str()) want.push_back(e.str);
        const std::vector<int> perm = map_tree_order_permutation(ids, want);
        std::vector<std::string> neue_files, neue_names;
        neue_files.reserve(g.map_files.size());
        neue_names.reserve(g.map_names.size());
        for (int idx : perm) {
            neue_files.push_back(g.map_files[static_cast<size_t>(idx)]);
            neue_names.push_back(g.map_names[static_cast<size_t>(idx)]);
        }
        g.map_files = std::move(neue_files);
        g.map_names = std::move(neue_names);
    }
    const JsonValue* tree = system.find("map_tree");
    if (tree && tree->is_obj()) {
        for (size_t i = 0; i < g.map_files.size(); ++i) {
            const JsonValue* tiefe = tree->find(map_file_id(g.map_files[i]));
            if (!tiefe) continue;
            const double wert = tiefe->number();
            if (!std::isfinite(wert)) continue;
            g.map_depth[i] = map_tree_depth_from(wert, true);
        }
    }
    map_tree_normalize(g.map_depth);   // keine Karte ohne Elternteil

    // B3: Gruppen (Ordner), Reihenfolge mit Gruppen und Karten-Icons lesen.
    // Das Dokument ist die Baum-Sicht; map_files/map_names/map_depth bleiben
    // die Karten-Sicht darauf und werden aus ihm abgeglichen.
    g.map_doc.files = g.map_files;
    g.map_doc.names = g.map_names;
    g.map_doc.groups.clear();
    const JsonValue* groups = system.find("map_groups");
    if (groups && groups->is_arr()) {
        for (const JsonValue& e : groups->arr) {
            if (!e.is_obj()) continue;
            const JsonValue* id = e.find("id");
            const JsonValue* name = e.find("name");
            if (!id || !id->is_str() || id->str.empty()) continue;
            bool doppelt = false;
            for (const MapTreeGroup& vor : g.map_doc.groups)
                if (vor.id == id->str) { doppelt = true; break; }
            if (doppelt) continue;
            g.map_doc.groups.push_back(MapTreeGroup{ id->str, name && name->is_str() ? name->str : id->str });
        }
    }
    g.map_doc.icons.clear();
    const JsonValue* icons = system.find("map_icons");
    if (icons && icons->is_obj()) {
        for (const auto& paar : icons->obj) {
            if (!paar.second.is_num()) continue;
            const double wert = paar.second.number();
            if (!std::isfinite(wert)) continue;
            const int icon = static_cast<int>(wert);
            if (!map_tree_icon_valid(icon)) continue;
            g.map_doc.icons.emplace_back(paar.first, icon);
        }
    }
    // Reihenfolge: map_order mischt Karten-IDs und "gruppe:<id>".
    std::vector<std::string> want;
    if (order && order->is_arr())
        for (const JsonValue& e : order->arr) if (e.is_str()) want.push_back(e.str);
    std::vector<std::pair<std::string, int>> tiefen;
    if (tree && tree->is_obj()) {
        for (const auto& paar : tree->obj) {
            if (!paar.second.is_num()) continue;
            const double wert = paar.second.number();
            if (!std::isfinite(wert)) continue;
            tiefen.emplace_back(paar.first, static_cast<int>(wert));
        }
    }
    // Ohne Gruppen bleibt der alte Weg maßgeblich: die Kartenreihenfolge wurde
    // oben schon über map_tree_order_permutation angewandt.
    if (g.map_doc.groups.empty()) {
        for (size_t i = 0; i < g.map_files.size(); ++i)
            tiefen.emplace_back(map_file_id(g.map_files[i]), g.map_depth[i]);
        want.clear();
        for (const std::string& f : g.map_files) want.push_back(map_file_id(f));
    }
    g.map_doc.rebuild(want, tiefen);
    maptree_sync_from_doc();
}

// Karten-Untermenü neu aufbauen (nach Anlegen/Löschen/Laden).
void rebuild_map_menu() {
    if (!g.menu_map) return;
    while (DeleteMenu(g.menu_map, ID_MENU_MAP_BASE, MF_BYCOMMAND)) {}
    // Trennlinie entfernen, falls schon vorhanden, und frisch setzen.
    const int count = GetMenuItemCount(g.menu_map);
    for (int i = count - 1; i >= 0; --i) {
        MENUITEMINFOW mi{};
        mi.cbSize = sizeof(mi);
        mi.fMask = MIIM_FTYPE;
        GetMenuItemInfoW(g.menu_map, i, TRUE, &mi);
        if (mi.fType & MFT_SEPARATOR) DeleteMenu(g.menu_map, i, MF_BYPOSITION);
    }
    if (!g.map_names.empty()) {
        AppendMenuW(g.menu_map, MF_SEPARATOR, 0, nullptr);
        for (size_t i = 0; i < g.map_names.size(); ++i) {
            AppendMenuW(g.menu_map, MF_STRING,
                        static_cast<UINT_PTR>(ID_MENU_MAP_BASE + i),
                        utf8_to_wide(g.map_names[i]).c_str());
        }
        if (g.cur_map >= 0 && g.cur_map < static_cast<int>(g.map_names.size())) {
            CheckMenuRadioItem(g.menu_map, ID_MENU_MAP_BASE,
                               static_cast<UINT>(ID_MENU_MAP_BASE + g.map_names.size() - 1),
                               ID_MENU_MAP_BASE + g.cur_map, MF_BYCOMMAND);
        }
    }
    maptree_fill();   // Etappe 18k: Baum parallel zum Menü pflegen
}

// ----------------------------------------------------------------------------
//  Etappe 18k: Kartenbaum (RPG-Maker-XP-Kartenliste)
//
//  Links unter der Palette: ein TreeView mit dem Projektnamen als Wurzel
//  und allen Karten als Einträge (Item-LPARAM = Karten-Index in map_files).
//  Doppelklick öffnet die Eigenschaften, Rechtsklick gibt ein Kontextmenü
//  (Eigenschaften / Umbenennen / Neue Karte / Löschen). Umbenennen läuft
//  in-place (TVS_EDITLABELS, wie im RPG Maker XP); das Label-Edit deserialisiert
//  NICHT ins Karten-JSON - beim Wechsel wird gespeichert wie gehabt (Strg+S).
// ----------------------------------------------------------------------------
// Index der ausdrücklich gesetzten Projektstartkarte, oder -1. Nur für die
// Markierung im Baum; die Spiel-Logik bleibt unangetastet.
int map_tree_start_index() {
    if (g.project_name.empty()) return -1;
    DocumentStore store;
    DocumentSnapshot snapshot;
    if (store.open(g.root, g.project_name, false, "system.json") != assets::Result::Ok ||
        store.observe(snapshot) != assets::Result::Ok || !snapshot.present) return -1;
    JsonValue system;
    if (!project_start_parse(snapshot.bytes, system)) return -1;
    const JsonValue* start = system.find("start");
    const JsonValue* map = start && start->is_obj() ? start->find("map") : nullptr;
    const JsonValue* flag = start && start->is_obj() ? start->find("use_project_position") : nullptr;
    if (!map || !map->is_str() || !flag || flag->type != JsonValue::Type::Bool || !flag->b) return -1;
    for (std::size_t i = 0; i < g.map_files.size(); ++i) {
        std::string id;
        if (playtest_map_id(g.map_files[i], id) && id == map->str) return static_cast<int>(i);
    }
    return -1;
}

// B3: Karten-Sicht (Dateiliste, Namen, Tiefen) aus dem Dokument abgleichen.
// Die Zeilen sind der Baum mit Ordnern; die Kartenliste lässt die Ordner
// heraus und bleibt in Baumreihenfolge. Die aktuelle Karte folgt ihrem
// Dateinamen, weil sich ihr Index verschoben haben kann.
void maptree_sync_from_doc() {
    const std::string cur_file =
        (g.cur_map >= 0 && static_cast<size_t>(g.cur_map) < g.map_files.size())
            ? g.map_files[static_cast<size_t>(g.cur_map)] : std::string();
    g.map_files = g.map_doc.files;
    g.map_names = g.map_doc.names;
    // Karten-Tiefen für die bestehenden Wege (Einrücken, Kontextmenü) aus den
    // Zeilen ziehen: eine Karte erbt die Tiefe ihrer Zeile.
    g.map_depth.assign(g.map_files.size(), 0);
    for (size_t i = 0; i < g.map_doc.rows.size() && i < g.map_doc.depth.size(); ++i) {
        const MapTreeRow& zeile = g.map_doc.rows[i];
        if (zeile.group || zeile.ref < 0 || zeile.ref >= static_cast<int>(g.map_depth.size())) continue;
        g.map_depth[static_cast<size_t>(zeile.ref)] = g.map_doc.depth[i];
    }
    if (!cur_file.empty()) {
        const auto it = std::find(g.map_files.begin(), g.map_files.end(), cur_file);
        g.cur_map = it != g.map_files.end() ? static_cast<int>(it - g.map_files.begin()) : -1;
    }
}

// B3: Zeilenindex eines Baumknotens. Der lParam trägt den Zeilenindex; die
// Wurzel und ungültige Knoten liefern -1.
int maptree_row_at(HTREEITEM item) {
    if (!g.map_tree || !item) return -1;
    TVITEMW it{};
    it.mask = TVIF_PARAM;
    it.hItem = item;
    if (!TreeView_GetItem(g.map_tree, &it)) return -1;
    const int row = static_cast<int>(it.lParam);
    return row >= 0 && row < static_cast<int>(g.map_doc.rows.size()) ? row : -1;
}

// B3: Mehrfachauswahl in den Baum malen. Der Win32-TreeView markiert von sich
// aus nur eine Zeile; die übrigen bekommen TVIS_SELECTED von Hand.
void maptree_apply_selection() {
    if (!g.map_tree) return;
    const HTREEITEM root = TreeView_GetRoot(g.map_tree);
    if (!root) return;
    std::vector<HTREEITEM> offen;
    for (HTREEITEM it = TreeView_GetChild(g.map_tree, root); it;
         it = TreeView_GetNextSibling(g.map_tree, it)) offen.push_back(it);
    while (!offen.empty()) {
        const HTREEITEM it = offen.back();
        offen.pop_back();
        const int row = maptree_row_at(it);
        const bool gewaehlt = row >= 0 && g.map_doc.sel.has(row);
        TVITEMW mark{};
        mark.mask = TVIF_HANDLE | TVIF_STATE;
        mark.hItem = it;
        mark.stateMask = TVIS_SELECTED;
        mark.state = gewaehlt ? TVIS_SELECTED : 0;
        SendMessageW(g.map_tree, TVM_SETITEMW, 0, reinterpret_cast<LPARAM>(&mark));
        for (HTREEITEM kind = TreeView_GetChild(g.map_tree, it); kind;
             kind = TreeView_GetNextSibling(g.map_tree, kind)) offen.push_back(kind);
    }
}

void maptree_fill() {
    first_run_refresh();   // B9: Häkchen folgen dem echten Kartenstand
    if (!g.map_tree) return;
    SendMessageW(g.map_tree, TVM_DELETEITEM, 0,
                 reinterpret_cast<LPARAM>(TVI_ROOT));
    // Wurzel: Projektname (Karten hängen darunter, XP-Stil).
    TVINSERTSTRUCTW ins{};
    ins.hParent = TVI_ROOT;
    ins.item.mask = TVIF_TEXT | TVIF_CHILDREN | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
    ins.item.iImage = MapIconRoot;
    ins.item.iSelectedImage = MapIconRoot;
    ins.hInsertAfter = TVI_FIRST;
    // Die Zeichenkette muss bis nach TreeView_InsertItem leben: ein direktes
    // utf8_to_wide(...).c_str() wäre bereits am Semikolon freigegeben.
    std::wstring project_label = utf8_to_wide(g.project_name);
    ins.item.pszText = project_label.data();
    ins.item.cChildren = 1;
    const HTREEITEM root = TreeView_InsertItem(g.map_tree, &ins);
    // Z8: Einrücktiefe -> echte Eltern/Kind-Knoten (XP-Kartenbaum). Die Tiefen
    // sind normalisiert (hoechstens eine Stufe tiefer als die Vorgängerin),
    // deshalb existiert für jede Tiefe genau ein Elternteil.
    std::vector<HTREEITEM> eltern;
    eltern.push_back(root);
    const int start_card = map_tree_start_index();
    const int start = g.map_doc.row_of_card(start_card);
    // B3: Der Baum zeichnet die ZEILEN des Dokuments - Karten und Gruppen.
    // Der lParam trägt den Zeilenindex (nicht mehr den Kartenindex), damit
    // Ordner und Mehrfachauswahl dieselbe Adresse haben.
    const int anzahl = static_cast<int>(g.map_doc.rows.size());
    for (int i = 0; i < anzahl; ++i) {
        const int tiefe = g.map_doc.row_depth(i);
        TVINSERTSTRUCTW mi{};
        mi.hParent = tiefe < static_cast<int>(eltern.size()) ? eltern[static_cast<size_t>(tiefe)] : root;
        mi.hInsertAfter = TVI_LAST;
        // Etappe 37/B3: Graphik wie im XP-Kartenbaum - Ordner für Gruppen und
        // Karten mit Unterkarten, Blatt für einfache Karten, Stern für den
        // Projektstart, dazu ein frei gewähltes Karten-Icon.
        mi.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
        std::wstring label = utf8_to_wide(g.map_doc.row_name(i));
        mi.item.pszText = label.data();
        mi.item.lParam = i;
        const bool ist_start = i == start && start >= 0;
        // Aufgeklappte Ordner zeigen das offene Icon; der Zustand steht erst
        // nach dem Einfügen fest, deshalb wird er unten nachgezogen.
        const int icon = g.map_doc.row_icon(i, start, false);
        mi.item.iImage = icon;
        mi.item.iSelectedImage = icon;
        const HTREEITEM neu = TreeView_InsertItem(g.map_tree, &mi);
        if (ist_start && neu) {
            TVITEMW mark{};
            mark.mask = TVIF_HANDLE | TVIF_STATE;
            mark.hItem = neu;
            mark.state = TVIS_BOLD;
            mark.stateMask = TVIS_BOLD;
            SendMessageW(g.map_tree, TVM_SETITEMW, 0, reinterpret_cast<LPARAM>(&mark));
        }
        if (tiefe + 1 < static_cast<int>(eltern.size())) eltern.resize(static_cast<size_t>(tiefe) + 1);
        eltern.push_back(neu);
        // Elternkarten aufgeklappt, damit die Kinder wie in XP sichtbar sind.
        if (tiefe > 0) {
            HTREEITEM p = eltern[static_cast<size_t>(tiefe)];
            if (p) SendMessageW(g.map_tree, TVM_EXPAND, TVE_EXPAND, reinterpret_cast<LPARAM>(p));
        }
    }
    // Wurzel aufklappen und aktuelle Karte markieren.
    SendMessageW(g.map_tree, TVM_EXPAND, TVE_EXPAND,
                 reinterpret_cast<LPARAM>(root));
    maptree_select_current();
    maptree_apply_selection();   // B3: die übrigen gewählten Zeilen nachmalen
    maptree_update_buttons();
}

// Markiert die Karte mit diesem Index im Baum (ohne Ladefehler auszulösen).
// Tiefensuche, weil Karten seit Z8 unter anderen Karten hängen können.
void maptree_select_index(int index) {
    if (!g.map_tree) return;
    const HTREEITEM root = TreeView_GetRoot(g.map_tree);
    if (!root || index < 0) { TreeView_SelectItem(g.map_tree, nullptr); maptree_update_buttons(); return; }
    // B3: Der lParam traegt Zeilenindizes; gesucht wird die Zeile der Karte.
    const int gesucht = g.map_doc.row_of_card(index);
    if (gesucht < 0) { TreeView_SelectItem(g.map_tree, nullptr); maptree_update_buttons(); return; }
    std::vector<HTREEITEM> offen;
    for (HTREEITEM it = TreeView_GetChild(g.map_tree, root); it;
         it = TreeView_GetNextSibling(g.map_tree, it)) offen.push_back(it);
    while (!offen.empty()) {
        const HTREEITEM it = offen.back();
        offen.pop_back();
        TVITEMEXW item{};
        item.mask = TVIF_PARAM;
        item.hItem = it;
        if (TreeView_GetItem(g.map_tree, &item) && static_cast<int>(item.lParam) == gesucht) {
            TreeView_SelectItem(g.map_tree, it);
            maptree_update_buttons();
            return;
        }
        for (HTREEITEM kind = TreeView_GetChild(g.map_tree, it); kind;
             kind = TreeView_GetNextSibling(g.map_tree, kind)) offen.push_back(kind);
    }
    TreeView_SelectItem(g.map_tree, nullptr);
    maptree_update_buttons();
}

// Markiert die aktuelle Karte im Baum.
void maptree_select_current() {
    if (g.cur_map < 0) { TreeView_SelectItem(g.map_tree, nullptr); maptree_update_buttons(); return; }
    maptree_select_index(g.cur_map);
}

// Z8: Einrücken (+1) oder Ausrücken (-1) im Kartenbaum. Ändert nur die Tiefe
// im Projekt (system.json "map_tree"), keine Kartendaten. Der Teilbaum wandert
// mit, damit keine Karte ohne Elternteil entsteht; bei einem Schreibfehler
// bleibt die alte Tiefe stehen.
bool maptree_indent(int delta) {
    // B3: Auf ZEILEN rechnen und die Mehrfachauswahl nutzen. Ohne Auswahl
    // gilt die Zeile unter dem Cursor (auch eine Gruppe).
    const int zeile = maptree_selected_row();
    if (delta == 0 || zeile < 0) return false;
    if (g.map_doc.sel.empty()) g.map_doc.sel.rows = { zeile };
    const std::vector<int> vorher_tiefen = g.map_doc.depth;
    const std::vector<std::string> vorher_files = g.map_files;
    const std::vector<std::string> vorher_names = g.map_names;
    const int anzahl = static_cast<int>(g.map_doc.selection_roots().size());
    if (!g.map_doc.shift_selection(delta)) {
        status_mode(delta > 0 ? L"Einrücken nicht möglich: keine Zeile darüber oder maximale Tiefe erreicht"
                              : L"Die Zeile steht bereits auf Stufe 0");
        return false;
    }
    maptree_sync_from_doc();
    if (!map_tree_save()) {
        g.map_doc.depth = vorher_tiefen;
        g.map_files = vorher_files;
        g.map_names = vorher_names;
        maptree_sync_from_doc();
        return false;
    }
    maptree_fill();
    status_mode(delta > 0 ? (anzahl > 1 ? L"Zeilen eingerückt" : L"Karte eingerückt")
                          : (anzahl > 1 ? L"Zeilen ausgerückt" : L"Karte ausgerückt"));
    return true;
}

// B3: Teilbaum per Drag&Drop umhängen - jetzt auf ZEILEN und mit der
// Mehrfachauswahl. `ziel` ist die Zielzeile in der Ausgangsliste, `als_kind`
// wählt Kind (Drag&Drop) oder Geschwister hinter dem Ziel-Teilbaum (Einfügen).
// Gleicher Speicher-/Rückroll-Weg wie maptree_indent.
bool maptree_move_rows(int ziel, bool als_kind) {
    if (g.map_doc.sel.empty()) {
        const int zeile = maptree_selected_row();
        if (zeile < 0) return false;
        g.map_doc.sel.rows = { zeile };
    }
    const std::vector<int> vorher_tiefen = g.map_doc.depth;
    const std::vector<MapTreeRow> vorher_rows = g.map_doc.rows;
    const std::vector<std::string> vorher_files = g.map_files;
    const std::vector<std::string> vorher_names = g.map_names;
    const MapTreeSelection vorher_sel = g.map_doc.sel;
    const int anzahl = static_cast<int>(g.map_doc.selection_roots().size());
    if (!g.map_doc.move_selection(ziel, als_kind)) return false;
    maptree_sync_from_doc();
    if (!map_tree_save()) {
        g.map_doc.depth = vorher_tiefen;
        g.map_doc.rows = vorher_rows;
        g.map_doc.sel = vorher_sel;
        g.map_files = vorher_files;
        g.map_names = vorher_names;
        maptree_sync_from_doc();
        return false;
    }
    maptree_fill();
    status_mode(anzahl > 1 ? L"Zeilen umgehängt" : L"Karte umgehängt");
    return true;
}

// Eine einzelne Karte umhängen (Neue Karte, Einfügen). Die Auswahl bleibt,
// wie sie war; nur diese Karte wandert.
bool maptree_move_card(int card, int ziel_card, bool als_kind) {
    const int zeile = g.map_doc.row_of_card(card);
    const int ziel = ziel_card < 0 ? -1 : g.map_doc.row_of_card(ziel_card);
    if (zeile < 0 || (ziel_card >= 0 && ziel < 0)) return false;
    const std::vector<int> vorher_tiefen = g.map_doc.depth;
    const std::vector<MapTreeRow> vorher_rows = g.map_doc.rows;
    const std::vector<std::string> vorher_files = g.map_files;
    const std::vector<std::string> vorher_names = g.map_names;
    if (!g.map_doc.move_card(card, ziel, als_kind)) return false;
    maptree_sync_from_doc();
    if (!map_tree_save()) {
        g.map_doc.depth = vorher_tiefen;
        g.map_doc.rows = vorher_rows;
        g.map_files = vorher_files;
        g.map_names = vorher_names;
        maptree_sync_from_doc();
        return false;
    }
    maptree_fill();
    return true;
}

// B3: modale Zieh-Schleife für den Kartenbaum (Standard-TreeView-Drag&Drop).
// Loslassen über einer Karte hängt den Teilbaum als ihr Kind ein (direkt hinter
// ihr). Esc/Fangverlust bricht ab. Die Zielrechnung (Block entfernen, hinter
// das Ziel einfügen, Tiefe = Ziel+1) ist portabel in map_tree_move geprüft.
void maptree_drag_drop(int von) {
    static bool s_dragging = false;
    if (s_dragging || !g.map_tree || g.props_dlg || von < 0) return;
    const int n = static_cast<int>(g.map_doc.rows.size());
    if (von >= n) return;
    // B3: Ist die gezogene Zeile Teil der Mehrfachauswahl, wandert die ganze
    // Auswahl. Sonst gilt nur diese Zeile (wie bisher).
    if (!g.map_doc.sel.has(von)) g.map_doc.sel.rows = { von };
    const std::vector<int> gezogen = g.map_doc.selection_covered();
    auto ist_gezogen = [&gezogen](int row) {
        return std::find(gezogen.begin(), gezogen.end(), row) != gezogen.end();
    };

    s_dragging = true;
    SetCapture(g.map_tree);
    int drop = -1;
    bool done = false, cancel = false;
    MSG msg;
    while (!done && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_MOUSEMOVE) {
            POINT pt{ GET_X_LPARAM(msg.lParam), GET_Y_LPARAM(msg.lParam) };
            MapWindowPoints(msg.hwnd, g.map_tree, &pt, 1);
            TVHITTESTINFO hit{};
            hit.pt = pt;
            HTREEITEM h = TreeView_HitTest(g.map_tree, &hit);
            int idx = -1;
            if (h && (hit.flags & TVHT_ONITEM)) {
                TVITEMW it{};
                it.mask = TVIF_PARAM;
                it.hItem = h;
                if (TreeView_GetItem(g.map_tree, &it)) idx = static_cast<int>(it.lParam);
            }
            // Kein Ziel auf sich selbst, im eigenen Teilbaum oder auf der Wurzel.
            if (idx < 0 || ist_gezogen(idx)) {
                idx = -1;
                h = nullptr;
            }
            drop = idx;
            TreeView_SelectDropTarget(g.map_tree, h);
            continue;
        }
        if (msg.message == WM_LBUTTONUP) { done = true; continue; }
        if (msg.message == WM_KEYDOWN) {
            if (msg.wParam == VK_ESCAPE) { cancel = true; done = true; }
            continue;
        }
        if (msg.message == WM_CAPTURECHANGED) {
            if (msg.hwnd == g.map_tree && msg.lParam != 0) { cancel = true; done = true; }
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    TreeView_SelectDropTarget(g.map_tree, nullptr);
    ReleaseCapture();
    s_dragging = false;
    if (cancel || !done || drop < 0) return;
    if (!g.map_tree || !IsWindow(g.map_tree)) return;   // Fenster mitten im Zug geschlossen
    if (g.props_dlg || drop >= static_cast<int>(g.map_doc.rows.size())) return;
    if (g.map_doc.row_depth(drop) >= MAP_TREE_MAX_DEPTH) {
        status_mode(L"Umhängen nicht möglich: maximale Tiefe erreicht");
        return;
    }
    maptree_move_rows(drop, true);
}

// B3: Die markierte Karte zur Projekt-Startkarte machen. Übernimmt die
// Startposition der Karte (map["start"], sonst Kartenmitte 0,0) und schreibt
// system.json über dieselbe Transaktion wie der Spielerstart per Klick. Der
// Baum markiert die Startkarte danach fett; der 3D-Marker wird aufgefrischt
// (er erscheint nur, wenn die Startkarte die gerade geladene Karte ist).
void maptree_set_start(int index) {
    if (g.props_dlg || index < 0 || static_cast<size_t>(index) >= g.map_files.size()) return;
    const std::string filename = g.map_files[static_cast<size_t>(index)];
    std::string map_id;
    if (!playtest_map_id(filename, map_id)) {
        data_prompt(g.main, L"Die Karte hat keine gültige Karten-ID.", L"Startkarte", MB_OK | MB_ICONERROR);
        return;
    }
    int matches = 0;
    for (const auto& file : g.map_files) {
        std::string id;
        if (playtest_map_id(file, id) && id == map_id) ++matches;
    }
    if (matches != 1) {
        data_prompt(g.main, L"Diese Karten-ID ist mehrdeutig. Bitte die doppelten Kartendateien prüfen.",
                    L"Startkarte", MB_OK | MB_ICONERROR);
        return;
    }
    // Startposition der Karte lesen (map["start"]); fehlt sie, Kartenmitte (0,0).
    double x = 0.0, z = 0.0;
    DocumentStore mstore;
    DocumentSnapshot msnap;
    if (mstore.open(g.root, g.project_name, true, filename) == assets::Result::Ok &&
        mstore.observe(msnap) == assets::Result::Ok && msnap.present) {
        JsonValue map;
        if (project_start_parse(msnap.bytes, map)) {
            const JsonValue* st = map.find("start");
            if (st && st->is_obj()) {
                const JsonValue* sx = st->find("x");
                const JsonValue* sz = st->find("z");
                if (sx && sx->is_num() && std::isfinite(sx->number())) x = sx->number();
                if (sz && sz->is_num() && std::isfinite(sz->number())) z = sz->number();
            }
        }
    }
    DocumentStore store;
    DocumentSnapshot snapshot;
    DocumentRecovery recovery;
    assets::Result result = store.open(g.root, g.project_name, false, "system.json");
    if (result == assets::Result::Ok) result = store.observe(snapshot);
    if (result == assets::Result::Ok && !snapshot.present) result = assets::Result::Missing;
    if (result != assets::Result::Ok) {
        document_result_notice(g.main, L"Startkarte nicht gespeichert", result, recovery, g.project_dir);
        return;
    }
    JsonValue system;
    if (!project_start_parse(snapshot.bytes, system)) {
        data_prompt(g.main, L"system.json ist nicht als gültiges Projektobjekt lesbar. Die Datei bleibt unverändert.",
                    L"Startkarte", MB_OK | MB_ICONERROR);
        return;
    }
    const ProjectStartEdit edit = project_start_prepare(system, map_id, x, z);
    if (!edit.ok) {
        data_prompt(g.main, utf8_to_wide(edit.error).c_str(), L"Startkarte", MB_OK | MB_ICONERROR);
        return;
    }
    if (edit.changed) result = store.save(snapshot, json_write(edit.value), recovery);
    if (result != assets::Result::Ok) {
        document_result_notice(g.main, L"Startkarte nicht gespeichert", result, recovery, g.project_dir);
        return;
    }
    refresh_project_start_marker();
    maptree_fill();
    maptree_select_index(index);
    status_mode((L"Startkarte festgelegt: " + utf8_to_wide(g.map_names[static_cast<size_t>(index)])).c_str());
    core::log_info("Startkarte festgelegt: " + map_id);
}

// B3: Kopierte Karte als Geschwister hinter dem Teilbaum der Quelle einfügen.
// Legt eine neue Kartendatei mit frischer ID an (Inhalt der Quelle, Name +
// " (Kopie)"), lädt sie und hängt sie auf gleicher Tiefe hinter die Quelle.
// maptree_move speichert Tiefen + Reihenfolge; die neue Karte bleibt aktuell.
void maptree_paste() {
    if (g.props_dlg || g.map_clipboard.empty()) return;
    const std::string source = g.map_clipboard;
    const auto sit = std::find(g.map_files.begin(), g.map_files.end(), source);
    if (sit == g.map_files.end()) {
        g.map_clipboard.clear();
        status_mode(L"Einfügen nicht möglich: die kopierte Karte existiert nicht mehr");
        return;
    }
    // Aktuelle Karte zuerst sichern (wie beim Anlegen); danach die Quelle lesen,
    // damit ungespeicherte Änderungen der Quelle in der Kopie landen.
    if (g.cur_map >= 0 && !prepare_map_departure()) return;
    const std::string previous = g.cur_map >= 0 && g.cur_map < static_cast<int>(g.map_files.size())
                                     ? g.map_files[static_cast<size_t>(g.cur_map)] : std::string();
    DocumentStore rstore;
    DocumentSnapshot rsnap;
    if (rstore.open(g.root, g.project_name, true, source) != assets::Result::Ok ||
        rstore.observe(rsnap) != assets::Result::Ok || !rsnap.present) {
        status_mode(L"Einfügen nicht möglich: die kopierte Karte ist nicht lesbar");
        return;
    }
    JsonValue map;
    if (!project_start_parse(rsnap.bytes, map) || !map.is_obj()) {
        data_prompt(g.main, L"Die kopierte Karte ist kein gültiges Kartenobjekt.",
                    L"Karte einfügen", MB_OK | MB_ICONERROR);
        return;
    }
    // Nächste freie ID: welt01, welt02, ... (wie "Neue Karte").
    int n = 1;
    std::string id;
    char buf[32];
    do {
        std::snprintf(buf, sizeof(buf), "welt%02d", n++);
        id = buf;
    } while (std::find(g.map_files.begin(), g.map_files.end(), id + ".json") != g.map_files.end() ||
             file_path_exists(g.project_dir + "\\maps\\" + id + ".json"));
    const JsonValue* name = map.find("name");
    const std::string base = name && name->is_str() ? name->str : map_file_id(source);
    map.set("name", JsonValue::make_str(base + " (Kopie)"));
    if (!editor_json_utf8(map) || !editor_json_serializable(map)) {
        data_prompt(g.main, L"Die Kopie enthält ungültiges Unicode oder eine nicht darstellbare Zahl.",
                    L"Karte einfügen", MB_OK | MB_ICONERROR);
        return;
    }
    const std::string directory = g.project_dir + "\\maps";
    DocumentStore store;
    DocumentSnapshot missing;   // Keine bestehende Karte darf ersetzt werden.
    DocumentRecovery recovery;
    assets::Result result = store.open(g.root, g.project_name, true, id + ".json");
    if (result == assets::Result::Ok) result = store.save(missing, json_write(map), recovery);
    if (result != assets::Result::Ok) {
        document_result_notice(g.main, L"Karte nicht eingefügt", result, recovery, directory);
        return;
    }
    core::log_info("Karte eingefügt (Kopie von " + source + "): " + id);
    scan_maps();
    const auto old = std::find(g.map_files.begin(), g.map_files.end(), previous);
    g.cur_map = old == g.map_files.end() ? -1 : static_cast<int>(old - g.map_files.begin());
    rebuild_map_menu();
    const auto created = std::find(g.map_files.begin(), g.map_files.end(), id + ".json");
    if (created == g.map_files.end() ||
        !load_map(static_cast<int>(created - g.map_files.begin()), true)) {
        MessageBoxW(g.main, L"Die Kopie wurde angelegt, konnte aber nicht geladen werden.",
                    L"Karte einfügen", MB_OK | MB_ICONERROR);
        maptree_select_current();
        return;
    }
    // Als Geschwister hinter den Teilbaum der Quelle hängen (gleiche Tiefe).
    // Die neue Karte liegt am Ende (c >= Ende des Quellen-Teilbaums); Einfügeindex
    // in der Restliste ist genau das Teilbaum-Ende.
    const auto src2 = std::find(g.map_files.begin(), g.map_files.end(), source);
    const auto neu2 = std::find(g.map_files.begin(), g.map_files.end(), id + ".json");
    if (src2 != g.map_files.end() && neu2 != g.map_files.end()) {
        const int s = static_cast<int>(src2 - g.map_files.begin());
        const int c = static_cast<int>(neu2 - g.map_files.begin());
        // Geschwister hinter den GANZEN Quellen-Teilbaum, gleiche Tiefe.
        maptree_move_card(c, s, false);
    }
    sync_object_list();
    sync_property_fields();
    update_title();
    status_mode(L"Karte eingefügt");
}

// Karten-Index des markierten Baum-Eintrags (-1 = Wurzel/nichts markiert).
int maptree_selected() {
    // B3: Der Baum adressiert Zeilen; die Editorwege brauchen Kartenindizes.
    // Eine gewaehlte Gruppe liefert -1 (sie ist keine Karte).
    const int row = maptree_row_at(main_tree_selection(g.map_tree));
    return row >= 0 ? g.map_doc.card_of_row(row) : -1;
}

// B3: Die gewaehlte ZEILE (auch Gruppen), -1 ohne Auswahl.
int maptree_selected_row() {
    return maptree_row_at(main_tree_selection(g.map_tree));
}

// Aktionen warten, bis ein bereits angeforderter Kartenwechsel einschließlich
// aller Datenrückfragen beendet ist. Nur die letzte Geste bleibt vorgemerkt.
void maptree_schedule_action() {
    if (!g.main || !main_map_action_can_post(g.map_action.kind != MapTreeActionKind::None,
        g.map_action_queued, g.data_prompt_active, g.map_selection_queued, g.map_selection_resolving)) return;
    g.map_action_queued = PostMessageW(g.main, WM_TREE_ACTION, 0, 0) != 0;
    if (!g.map_action_queued) g.map_action = {};
}

void maptree_queue_action(MapTreeActionKind kind, int index, LPARAM position = 0) {
    if (g.project_dir.empty() || (index >= 0 && static_cast<size_t>(index) >= g.map_files.size())) {
        g.map_action = {};
        return;
    }
    MapTreeAction action;
    action.kind = kind;
    action.index = index;
    action.position = position;
    action.project_epoch = g.project_epoch;
    try {
        if (index >= 0) action.file = g.map_files[static_cast<size_t>(index)];
    } catch (...) {
        g.map_action = {}; // keine Ausnahme aus einem Win32-Callback
        return;
    }
    g.map_action = std::move(action);
    if (index >= 0 && index != g.cur_map && !g.map_selection_queued && !g.map_selection_resolving) {
        g.map_selection_queued = PostMessageW(g.main, WM_RECONCILE_MAP_SELECTION, 0, 0) != 0;
        if (!g.map_selection_queued) {
            g.map_action = {};
            maptree_select_current();
            return;
        }
    }
    maptree_schedule_action();
}

bool maptree_action_matches(const MapTreeAction& action) {
    const std::string_view current_file = g.cur_map >= 0 &&
        static_cast<size_t>(g.cur_map) < g.map_files.size()
        ? std::string_view(g.map_files[static_cast<size_t>(g.cur_map)]) : std::string_view{};
    return main_map_action_target_matches(action.index, maptree_selected(), g.cur_map,
        action.project_epoch, g.project_epoch, action.file, current_file);
}

void maptree_update_buttons() {
    if (!g.main) return;
    const bool available = !g.props_dlg && !g.project_dir.empty();
    const int selected = maptree_selected();
    EnableWindow(GetDlgItem(g.main, IDC_MAP_NEW_BUTTON), available ? TRUE : FALSE);
    // Während eines noch nicht abgeglichenen Wechsels keine Aktion auf der
    // vorherigen Karte anbieten. Nach erfolgreichem Laden wird erneut gesetzt.
    EnableWindow(GetDlgItem(g.main, IDC_MAP_PROPS_BUTTON),
                 available && selected >= 0 && selected == g.cur_map ? TRUE : FALSE);
}

// Umbenennen: Namen der Karte in map_root + Liste aktualisieren
// (gespeichert wie üblich per Strg+S, g.dirty markiert die Karte).
bool maptree_apply_rename(int index, const std::string& new_name) {
    if (index < 0 || index >= static_cast<int>(g.map_files.size()) ||
        index != g.cur_map || new_name.empty()) return false;
    if (!object_props_field_unique(g.map_root, "name")) {
        // Keine modale Nachrichtenschleife innerhalb von TVN_ENDLABELEDIT.
        PostMessageW(g.main, WM_TREE_RENAME_WARNING, 1, 0);
        return false;
    }
    if (!g.map_root.find("name") && event_editor_open()) {
        PostMessageW(g.main, WM_TREE_RENAME_WARNING, 2, 0);
        return false;
    }
    push_undo("Karte umbenannt");   // Z8: Umbenennen rückgängig (Name steht in der Karte)
    g.map_root.set("name", JsonValue::make_str(new_name));
    // Ein fehlendes name kann die Wurzel-Paarliste umallozieren.
    g.objects = g.map_root.find("objects");
    g.dirty = true;
    update_title();
    g.map_names[index] = new_name;
    // Nicht den Baum mitten in TVN_ENDLABELEDIT löschen und neu aufbauen.
    PostMessageW(g.main, WM_REBUILD_MAP_MENU, 0, 0);
    core::log_info("Karte umbenannt: " + g.map_files[index] + " -> '" +
                   new_name + "' (Strg+S speichert)");
    return true;
}

// ------------------------------------------------------------
//  Objekt-Operationen (arbeiten NUR auf den Kartendaten)
// ------------------------------------------------------------
float base_y_at(float x, float z) {
    if (!g.terrain || !std::isfinite(x) || !std::isfinite(z)) return 0.0f;
    const float half_w = g.terrain->width() * 0.5f, half_h = g.terrain->height() * 0.5f;
    if (!std::isfinite(half_w) || !std::isfinite(half_h) || half_w <= 0.0f || half_h <= 0.0f)
        return 0.0f;
    // Terrain::height_at klemmt zwar Indizes, castet aber vorher nach int.
    // Positionen vorher auf die Kartengrenze begrenzen, um auch große
    // unveränderte Altkoordinaten sicher zu behandeln.
    return g.terrain->height_at(std::clamp(x, -half_w, half_w), std::clamp(z, -half_h, half_h));
}

const Prefab* prefab_of(const std::string& type) {
    for (const Prefab& p : g.prefabs) {
        if (p.id == type) return &p;
    }
    return nullptr;
}

std::string obj_type(int i) {
    if (!g.objects || i < 0 || i >= static_cast<int>(g.objects->arr.size())) return "";
    const JsonValue* t = g.objects->arr[i].find("type");
    return t ? t->str : "";
}

float obj_number(int i, const char* key, float fallback) {
    if (!g.objects || i < 0 || i >= static_cast<int>(g.objects->arr.size())) return fallback;
    const JsonValue* v = g.objects->arr[i].find(key);
    if (!v || !v->is_num() || !std::isfinite(v->number()) || std::fabs(v->number()) > 1000000.0)
        return fallback;
    return static_cast<float>(v->number());
}

bool object_viewable(int i) {
    return g.objects && i >= 0 && static_cast<size_t>(i) < g.objects->arr.size() &&
           object_props_viewable(g.objects->arr[static_cast<size_t>(i)]);
}

// Etappe 19c/38: zentrales Umschalten der fünf Modi. Die Text-Radios in der
// Palette sind zugunsten der Toolbar-Icons entfernt; die IDs bleiben nur für
// alte Nachrichten erhalten. Prefab-Liste und Kontextmenü wechseln den Modus
// weiterhin über diese Funktion.
void set_mode(int mode) {
    cancel_object_drag();
    g.area_selecting = false;
    g.area_selection = {};
    g.tool_ready = true;   // B9: ab jetzt darf der Modus gespeichert werden
    g.place_mode  = (mode == 1);
    g.move_mode   = (mode == 3);
    g.paint_mode  = (mode == 4);
    g.height_mode = (mode == 5);
    const int ids[6] = { 0, IDC_BTN_PLACE, IDC_BTN_SELECT, IDC_BTN_MOVE,
                         IDC_BTN_PAINT, IDC_BTN_HEIGHT };
    for (int m = 1; m <= 5; ++m) {
        // Etappe 38: vorhandene Fenster weiterschalten, fehlende Palette-
        // Radios aber nicht über nullptr ansprechen.
        if (HWND radio = GetDlgItem(g.palette.window, ids[m]))
            SendMessageW(radio, BM_SETCHECK, (m == mode) ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    // Etappe 30: Menü „Modus“ folgt dem gewählten Werkzeug.
    g.layer = editor_layer_for_tool(mode, g.layer);
    if (g.menu_layer)
        CheckMenuRadioItem(g.menu_layer, ID_MENU_LAYER_TERRAIN, ID_MENU_LAYER_EVENTS,
                           ID_MENU_LAYER_TERRAIN + static_cast<int>(g.layer), MF_BYCOMMAND);
    toolbar_sync_layer();
    toolbar_sync_tool();
    toolbar_sync_shape();   // B2: Form bleibt sichtbar, auch beim Werkzeugwechsel
}

// Etappe 19c: Anzeigename/Material eines Objekts fuer Liste und Introspektion.
std::string obj_display_name(int i) {
    const std::string type = obj_type(i);
    if (const Prefab* pr = prefab_of(type)) return pr->name;
    return type;
}

std::string obj_material(int i) {
    if (!g.objects || i < 0 || i >= static_cast<int>(g.objects->arr.size())) return {};
    const JsonValue* t = g.objects->arr[i].find("tex");
    return (t && t->is_str()) ? t->str : std::string();
}

// Sortiert nach der double-Näherung, auch außerhalb des Viewport-Bereichs.
// NaN darf die strikte Ordnung von stable_sort nicht verletzen.
double obj_sort_number(int i, const char* key) {
    if (!g.objects || i < 0 || static_cast<size_t>(i) >= g.objects->arr.size()) return 0.0;
    const JsonValue* v = g.objects->arr[static_cast<size_t>(i)].find(key);
    const double n = v ? v->number(0.0) : 0.0;
    return std::isnan(n) ? 0.0 : n;
}

// Sortierschluessel der Objektliste (Spalte in g.obj_sort_col).
bool obj_sort_less(int a, int b) {
    switch (g.obj_sort_col) {
        case 1:  return obj_display_name(a) < obj_display_name(b);
        case 2:  return obj_type(a) < obj_type(b);
        case 3:  return obj_sort_number(a, "x") < obj_sort_number(b, "x");
        case 4:  return obj_sort_number(a, "z") < obj_sort_number(b, "z");
        case 5:  return obj_sort_number(a, "rot") < obj_sort_number(b, "rot");
        case 6:  return obj_material(a) < obj_material(b);
        default: return a < b;
    }
}

int obj_row_of(int index) {
    for (int r = 0; r < static_cast<int>(g.obj_order.size()); ++r)
        if (g.obj_order[r] == index) return r;
    return -1;
}

int object_list_selected() {
    if (!g.list_objs) return -1;
    const int row = ListView_GetNextItem(g.list_objs, -1, LVNI_SELECTED);
    if (row < 0) return -1;
    LVITEMW item{};
    item.mask = LVIF_PARAM;
    item.iItem = row;
    return ListView_GetItem(g.list_objs, &item) ? static_cast<int>(item.lParam) : -1;
}

// Etappe 38: Auswahl der Event-/NPC-Liste als Art + Index (siehe
// event_npc_lparam). Events sind negativ kodiert und daher nicht mit einem
// Objektindex verwechselbar.
bool marker_list_selected(EventNpcKind& kind, std::size_t& index) {
    if (!g.list_markers) return false;
    const int row = ListView_GetNextItem(g.list_markers, -1, LVNI_SELECTED);
    if (row < 0) return false;
    LVITEMW item{};
    item.mask = LVIF_PARAM;
    item.iItem = row;
    return ListView_GetItem(g.list_markers, &item) &&
           event_npc_decode(static_cast<std::intptr_t>(item.lParam), kind, index);
}

// Etappe 19c: Objektliste als JSON-Schnappschuss nach log/editor_objects.json.
// Texte lassen sich prozessfremd nicht per SendMessage lesen (siehe BACKLOG);
// eine Datei im Log-Verzeichnis kann jedes Werkzeug - und hilft beim Debuggen.
void write_objects_introspection() {
    JsonValue list = JsonValue::make_arr();
    const size_t count = g.objects ? g.objects->arr.size() : 0;
    for (size_t i = 0; i < count; ++i) {
        const int index = static_cast<int>(i);
        const JsonValue& object = g.objects->arr[i];
        JsonValue entry = JsonValue::make_obj();
        entry.set("i", JsonValue::make_integer(std::to_string(i)));
        entry.set("type", JsonValue::make_str(obj_type(index)));
        entry.set("name", JsonValue::make_str(obj_display_name(index)));
        for (const char* key : {"x", "z", "rot"}) {
            const JsonValue* v = object.find(key);
            entry.set(key, v && v->is_num() ? *v : JsonValue::make_num(0.0));
        }
        entry.set("tex", JsonValue::make_str(obj_material(index)));
        list.arr.push_back(std::move(entry));
    }
    const std::string js = json_write(list);
    static std::string cache;
    if (js == cache) return;
    cache = js;
    write_file(g.root + "\\log\\editor_objects.json", js);
}

void sync_object_list() {
    if (!g.list_objs) return;
    const bool was_syncing = g.syncing_object_list;
    g.syncing_object_list = true;
    if (!g.objects) {
        ListView_DeleteAllItems(g.list_objs);
        g.obj_order.clear();
        g.syncing_object_list = was_syncing;
        write_objects_introspection();
        sync_marker_list();
        return;
    }
    // Etappe 19b: durchgehend W-Varianten - die Namen kommen als UTF-8 aus
    // dem Karten-JSON und dürfen nicht durch die ANSI-Codepage (CP1252)
    // laufen, sonst erscheint "Hütte" in der Liste doppelt kodiert (Ã-Form).
    // Zeilenreihenfolge: Datenreihenfolge oder Sortierung nach Spalte.
    const int n = static_cast<int>(g.objects->arr.size());
    g.obj_order.assign(static_cast<size_t>(n), 0);
    for (int i = 0; i < n; ++i) g.obj_order[static_cast<size_t>(i)] = i;
    if (g.obj_sort_col >= 0) {
        std::stable_sort(g.obj_order.begin(), g.obj_order.end(),
                         [](int a, int b) { return obj_sort_less(a, b); });
        if (!g.obj_sort_asc) std::reverse(g.obj_order.begin(), g.obj_order.end());
    }
    ListView_DeleteAllItems(g.list_objs);
    std::vector<std::string> known_types;
    known_types.reserve(g.prefabs.size());
    for (const Prefab& p : g.prefabs) known_types.push_back(p.id);
    wchar_t buf[160];
    for (int row = 0; row < n; ++row) {
        const int i = g.obj_order[static_cast<size_t>(row)];
        const ObjectListInfo info = object_list_info(
            i >= 0 && i < n ? &g.objects->arr[static_cast<size_t>(i)] : nullptr, known_types);
        LVITEMW it{};
        it.mask = LVIF_TEXT | LVIF_PARAM | LVIF_IMAGE;
        it.iItem = row;
        it.iSubItem = 0;
        it.lParam = i;                      // Zeile -> Objektindex
        it.iImage = info.image;             // Etappe 37: Zustands-Icon
        std::swprintf(buf, 160, L"%d", i + 1);
        it.pszText = buf;
        const int idx = ListView_InsertItem(g.list_objs, &it);
        const std::wstring name = utf8_to_wide(obj_display_name(i));
        ListView_SetItemText(g.list_objs, idx, 1, const_cast<wchar_t*>(name.c_str()));
        const std::wstring type = utf8_to_wide(info.type);
        ListView_SetItemText(g.list_objs, idx, 2, const_cast<wchar_t*>(type.c_str()));
        const ObjectPropsForm values = object_props_read(g.objects->arr[static_cast<size_t>(i)]);
        const std::wstring x = utf8_to_wide(values.x), z = utf8_to_wide(values.z);
        const std::wstring rotation = utf8_to_wide(values.rotation) + L"°";
        ListView_SetItemText(g.list_objs, idx, 3, const_cast<wchar_t*>(x.c_str()));
        ListView_SetItemText(g.list_objs, idx, 4, const_cast<wchar_t*>(z.c_str()));
        ListView_SetItemText(g.list_objs, idx, 5, const_cast<wchar_t*>(rotation.c_str()));
        const std::wstring mat = utf8_to_wide(info.material);
        ListView_SetItemText(g.list_objs, idx, 6, const_cast<wchar_t*>(mat.c_str()));
    }
    const int sel_row = obj_row_of(g.sel_obj);
    if (sel_row >= 0)
        ListView_SetItemState(g.list_objs, sel_row, LVIS_SELECTED | LVIS_FOCUSED,
                              LVIS_SELECTED | LVIS_FOCUSED);
    g.syncing_object_list = was_syncing;
    write_objects_introspection();
    sync_marker_list();
}

// Etappe 38: zweite Liste im Inspektor. Sie wird zusammen mit der Objektliste
// aktualisiert, damit jeder bestehende Kartenwechsel/Undo auch die Zähler und
// Positionen aktualisiert. Ungültige Marker erscheinen nicht als Zeile, zählen
// aber mit - genau wie im Karten-JSON.
void sync_marker_list() {
    if (!g.list_markers) return;
    const std::vector<EventNpcRow> rows = event_npc_rows(g.map_root);
    const EventNpcCounts counts = event_npc_counts(g.map_root);
    g.syncing_marker_list = true;
    SendMessageW(g.list_markers, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(g.list_markers);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const EventNpcRow& row = rows[i];
        LVITEMW item{};
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = static_cast<int>(i);
        item.pszText = const_cast<wchar_t*>(utf8_to_wide(row.art).c_str());
        item.lParam = event_npc_lparam(row.kind, row.index);
        const int at = ListView_InsertItem(g.list_markers, &item);
        if (at < 0) continue;
        const std::wstring name = utf8_to_wide(row.name);
        const std::wstring x = utf8_to_wide(row.x);
        const std::wstring z = utf8_to_wide(row.z);
        ListView_SetItemText(g.list_markers, at, 1, const_cast<wchar_t*>(name.c_str()));
        ListView_SetItemText(g.list_markers, at, 2, const_cast<wchar_t*>(x.c_str()));
        ListView_SetItemText(g.list_markers, at, 3, const_cast<wchar_t*>(z.c_str()));
    }
    if (HWND label = GetDlgItem(g.inspector.window, IDC_LBL_MARKERS))
        SetWindowTextW(label, utf8_to_wide(event_npc_summary(counts)).c_str());
    if (g.marker_selection.kind != MapMarkerKind::None &&
        g.marker_selection.map_epoch == g.map_epoch) {
        const std::intptr_t wanted = event_npc_lparam(
            g.marker_selection.kind == MapMarkerKind::Npc ? EventNpcKind::Npc : EventNpcKind::Event,
            g.marker_selection.index);
        for (int i = 0; i < ListView_GetItemCount(g.list_markers); ++i) {
            LVITEMW item{};
            item.mask = LVIF_PARAM;
            item.iItem = i;
            if (ListView_GetItem(g.list_markers, &item) && item.lParam == wanted) {
                ListView_SetItemState(g.list_markers, i, LVIS_SELECTED | LVIS_FOCUSED,
                                      LVIS_SELECTED | LVIS_FOCUSED);
                break;
            }
        }
    }
    SendMessageW(g.list_markers, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g.list_markers, nullptr, FALSE);
    g.syncing_marker_list = false;
}

void sync_property_fields() {
    const JsonValue* object = nullptr;
    if (g.objects && g.sel_obj >= 0 && static_cast<size_t>(g.sel_obj) < g.objects->arr.size())
        object = &g.objects->arr[static_cast<size_t>(g.sel_obj)];
    const bool valid = object && object->is_obj();
    g.object_form = valid ? object_props_read(*object) : ObjectPropsForm{};
    const HWND controls[4] = {g.ed_x, g.ed_z, g.ed_rot, g.ed_tex};
    const char* keys[4] = {"x", "z", "rot", "tex"};
    const std::string values[4] = {g.object_form.x, g.object_form.z,
                                    g.object_form.rotation, g.object_form.material};
    bool protected_field = false;
    for (int i = 0; i < 4; ++i) {
        SetWindowTextW(controls[i], utf8_to_wide(values[i]).c_str());
        // Nur Felder freigeben, die das Win32-Control unverändert zurückgeben
        // kann. Alte Texte mit NUL/Zeilenumbruch oder Überlänge bleiben so
        // auch bei Änderungen an anderen Feldern unangetastet.
        std::string returned;
        g.object_field_editable[i] = valid && controls[i] && object_props_field_unique(*object, keys[i]) &&
                                     editor_single_line(values[i]) && control_text_strict(controls[i], returned) &&
                                     returned == values[i];
        if (valid && !g.object_field_editable[i]) protected_field = true;
        EnableWindow(controls[i], g.object_field_editable[i] ? TRUE : FALSE);
    }
    EnableWindow(GetDlgItem(g.inspector.window, IDC_BTN_APPLY), valid ? TRUE : FALSE);
    const wchar_t* hint = !object ? L"Objekt auswählen."
        : !valid ? L"Ungültiger Eintrag: Eigenschaften gesperrt."
        : protected_field ? L"Feld gesperrt: mehrfach oder nicht darstellbar."
        : !object_props_viewable(*object) ? L"Ungültige/extreme Position: keine Vorschau."
        : L"Änderungen übernehmen, dann mit Strg+S speichern.";
    // Etappe 27a: Überschrift und Kartensicht nach Kontext (Karte/Objekt).
    const JsonValue* map_name = g.map_root.is_obj() ? g.map_root.find("name") : nullptr;
    const InspectorSummary summary = inspector_summary(g.map_root, g.objects, g.sel_obj,
        map_name && map_name->is_str() ? map_name->str : std::string(),
        valid ? obj_display_name(g.sel_obj) : std::string());
    SetWindowTextW(GetDlgItem(g.inspector.window, IDC_GRP_PROPS), utf8_to_wide(summary.title).c_str());
    if (summary.context == InspectorContext::Map) {
        SetWindowTextW(GetDlgItem(g.inspector.window, IDC_LBL_PROPS_HINT),
                       utf8_to_wide(inspector_map_hint(summary)).c_str());
        return;
    }
    SetWindowTextW(GetDlgItem(g.inspector.window, IDC_LBL_PROPS_HINT), hint);
}

bool object_current_form(ObjectPropsForm& form, HWND* invalid = nullptr) {
    form = g.object_form;
    const HWND controls[4] = {g.ed_x, g.ed_z, g.ed_rot, g.ed_tex};
    std::string* values[4] = {&form.x, &form.z, &form.rotation, &form.material};
    for (int i = 0; i < 4; ++i) {
        if (g.object_field_editable[i] && !control_text_strict(controls[i], *values[i])) {
            if (invalid) *invalid = controls[i];
            return false;
        }
    }
    return true;
}

bool object_form_pending() {
    if (!g.objects || g.sel_obj < 0 || static_cast<size_t>(g.sel_obj) >= g.objects->arr.size() ||
        !g.objects->arr[static_cast<size_t>(g.sel_obj)].is_obj()) return false;
    ObjectPropsForm current;
    return !object_current_form(current) || !object_props_equal(current, g.object_form);
}

// Bei Aktionen, die die Felder ersetzen, darf nichts still verschwinden.
// Ja übernimmt, Nein verwirft nur die Formulareingaben, Abbrechen bleibt hier.
bool resolve_object_edits(bool refresh_list) {
    if (!object_form_pending()) return true;
    HWND owner = GetActiveWindow();
    if (!owner) owner = g.main;
    const int choice = data_prompt(owner,
        L"Nicht übernommene Objekt-Eingaben übernehmen?\r\n\r\n"
        L"Ja: übernehmen   Nein: verwerfen   Abbrechen: zurück",
        L"Objekteigenschaften", MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON3);
    if (choice == IDYES) return apply_property_fields(refresh_list);
    if (choice != IDNO) return false;
    sync_property_fields();
    return true;
}

void restore_object_list_selection() {
    if (!g.list_objs) return;
    const bool was_syncing = g.syncing_object_list;
    g.syncing_object_list = true;
    ListView_SetItemState(g.list_objs, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    const int row = obj_row_of(g.sel_obj);
    if (row >= 0)
        ListView_SetItemState(g.list_objs, row, LVIS_SELECTED | LVIS_FOCUSED,
                              LVIS_SELECTED | LVIS_FOCUSED);
    g.syncing_object_list = was_syncing;
}

bool select_object(int i) {
    const int count = g.objects ? static_cast<int>(g.objects->arr.size()) : 0;
    const int next = (i >= 0 && i < count) ? i : -1;
    if (next == g.sel_obj) {
        if (next >= 0) g.marker_selection = {};
        return true;
    }
    if (!resolve_object_edits(false)) return false;
    cancel_object_drag();
    g.sel_obj = next;
    if (next >= 0) g.marker_selection = {};
    sync_object_list();
    sync_property_fields();
    return true;
}

void status_mode(const wchar_t* text) {
    g.status_mode = text;
}

void focus_camera_point(float x, float z, float y) {
    if (g.cam_top_down) {
        g.cam_pos = math::Vec3{x, y + 200.0f, z};
        g.cam_yaw = 0.0f;
        g.cam_pitch = -math::PI * 0.5f;
    } else {
        g.cam_pos = math::Vec3{x, y + 12.0f, z + 18.0f};
        g.cam_yaw = math::PI;
        g.cam_pitch = -0.45f;
    }
}

// Etappe 38: Klick in der Event-/NPC-Liste = Auswahl + Kamera an die Stelle.
// Der Doppelklick öffnet anschließend genau den Editor, der zur Art passt.
void focus_marker(EventNpcKind kind, std::size_t index) {
    const MapMarkerKind marker_kind =
        kind == EventNpcKind::Npc ? MapMarkerKind::Npc : MapMarkerKind::Event;
    MapMarker marker;
    if (!map_marker_read(g.map_root, marker_kind, index, marker)) return;
    g.sel_obj = -1;
    g.marker_selection = map_marker_select(g.map_root, marker_kind, index, g.map_epoch);
    const float x = static_cast<float>(marker.x);
    const float z = static_cast<float>(marker.z);
    focus_camera_point(x, z, base_y_at(x, z) + static_cast<float>(marker.y));
    sync_object_list();
    const JsonValue* item = map_marker_item(g.map_root, marker_kind, index);
    const std::string fallback = marker.sign ? "Schild" : (kind == EventNpcKind::Npc ? "NPC" : "Event");
    const std::wstring name = utf8_to_wide(item ? event_npc_name(*item, fallback) : fallback);
    status_mode((std::wstring(kind == EventNpcKind::Npc ? L"NPC " : L"Event ") + name +
                 L" — Kamera darauf gerichtet").c_str());
}

void open_marker_editor(EventNpcKind kind, std::size_t index) {
    if (index > static_cast<std::size_t>(INT_MAX)) return;
    if (kind == EventNpcKind::Npc) open_placement_dialog(static_cast<int>(index));
    else open_event_at(static_cast<int>(index));
}

// ------------------------------------------------------------
//  Undo/Redo (Etappe 17c, erweitert Z8): Schnappschuss der GANZEN Karte.
//  Bis Z8 lag nur g.objects im Schnappschuss - Events, Seiten, Befehle,
//  NPCs, Terrain/Splats und die Karten-Eigenschaften waren damit nicht
//  rückgängig zu machen. Jetzt ist der Schnappschuss das vollständige
//  Karten-JSON; push_undo() VOR jeder Änderung aufrufen.
//  Für Änderungen, die auch scheitern können, erst json_write() merken und
//  den Schnappschuss nur bei Erfolg ablegen (push_undo_text) - ein
//  fehlgeschlagener Klick soll kein leeres Undo hinterlassen.
// ------------------------------------------------------------
// B9: Der Verlauf heißt jetzt undo_history.h (benannte Schritte, Limit 50,
// gleicher Stand erzeugt keinen Schritt). Die Namen erscheinen im Fenster
// "Verlauf" und in der Statuszeile, damit klar ist, WAS Strg+Z zurücknimmt.
void push_undo_text(const std::string& label, std::string text) {
    if (!g.map_root.is_obj()) return;
    if (!undo_history_push(g.undo, label, std::move(text))) return;
    undo_history_refresh();
}

void push_undo_text(std::string text) { push_undo_text(std::string(), std::move(text)); }

void push_undo(const std::string& label) {
    if (!g.map_root.is_obj()) return;
    push_undo_text(label, json_write(g.map_root));
}

void push_undo() { push_undo(std::string()); }

// Nach einem Schnappschuss-Wechsel kann sich ALLES geändert haben: Zeiger neu
// holen, Terrain neu bauen, offene Fenster neu befüllen. F6 behält seinen
// Selektor, weil ev_refresh() Pfade und Formulare aus dem neuen Baum ableitet.
void restore_map_snapshot(const std::string& text) {
    cancel_object_drag();
    g.area_selecting = false;
    g.area_selection = {};
    if (GetCapture() == g.view) ReleaseCapture();
    JsonValue v;
    try {
        v = json_parse(text);
    } catch (...) {
        core::log_error("Undo: Schnappschuss ungültig");
        return;
    }
    if (!v.is_obj()) {
        core::log_error("Undo: Schnappschuss ist kein Kartenobjekt");
        return;
    }
    g.map_root = std::move(v);
    g.objects = g.map_root.find("objects");
    g.sel_obj = -1;
    g.marker_selection = MapMarkerSelection{};
    g.marker_selection.map_epoch = g.map_epoch;
    g.map_action_queued = false;
    g.dirty = true;

    regen_terrain();                 // Höhen/Größe/Splats können sich ändern
    apply_map_atmosphere_editor();    // Nebel/Panorama
    refresh_project_start_marker();
    if (g_ts.win) ts_fill_splats();   // F7 offen: Bodenliste nachziehen
    if (event_editor_open()) ev_refresh();   // F6-Referenzen/Formulare neu ableiten
    sync_object_list();
    sync_property_fields();
    issues_scan_map();
    if (g.cur_map >= 0 && g.cur_map < static_cast<int>(g.map_names.size())) {
        const JsonValue* nm = g.map_root.find("name");
        if (nm && nm->is_str() && g.map_names[g.cur_map] != nm->str) {
            g.map_names[g.cur_map] = nm->str;
            rebuild_map_menu();
            maptree_fill();
            maptree_select_current();
        }
    }
    update_title();
}

void undo_action() {
    cancel_object_drag();
    // Der Eigenschaften-Dialog hält einen "vorher"-Stand; ein Undo darunter
    // würde ihn beim nächsten OK mit alten Werten überschreiben.
    if (g.props_dlg) { status_mode(L"Rückgängig: bitte Karten-Eigenschaften schließen"); return; }
    if (!resolve_object_edits()) return;
    // Offene F6-Eingaben NICHT stillschweigend übernehmen oder verwerfen: der
    // Schnappschuss ersetzt den Baum, auf den sich die Felder beziehen.
    if (event_editor_open() && event_editor_pending()) {
        status_mode(L"Rückgängig: im Event-Editor zuerst Übernehmen oder Verwerfen");
        return;
    }
    if (g.undo.undo.empty()) { status_mode(L"Nichts rückgängig"); return; }
    if (!g.map_root.is_obj()) return;
    std::string text, label;
    if (!undo_history_undo(g.undo, json_write(g.map_root), text, label)) return;
    restore_map_snapshot(text);
    undo_history_refresh();
    status_mode((L"Rückgängig: " + utf8_to_wide(label)).c_str());
}

void redo_action() {
    cancel_object_drag();
    if (g.props_dlg) { status_mode(L"Wiederholen: bitte Karten-Eigenschaften schließen"); return; }
    if (!resolve_object_edits()) return;
    if (event_editor_open() && event_editor_pending()) {
        status_mode(L"Wiederholen: im Event-Editor zuerst Übernehmen oder Verwerfen");
        return;
    }
    if (g.undo.redo.empty()) { status_mode(L"Nichts wiederholen"); return; }
    if (!g.map_root.is_obj()) return;
    std::string text, label;
    if (!undo_history_redo(g.undo, json_write(g.map_root), text, label)) return;
    restore_map_snapshot(text);
    undo_history_refresh();
    status_mode((L"Wiederholt: " + utf8_to_wide(label)).c_str());
}

void place_object(float x, float z) {
    if (!g.objects || !g.objects->is_arr() || g.cur_map < 0 ||
        g.sel_prefab < 0 || g.sel_prefab >= static_cast<int>(g.prefabs.size())) return;
    cancel_object_drag();
    push_undo("Objekt gesetzt");
    // Raster-Rasten (wie im alten Editor); G kann es ganz ausschalten.
    const float grid = active_grid();
    if (grid > 0.0f) {
        x = std::round(x / grid) * grid;
        z = std::round(z / grid) * grid;
    }

    JsonValue obj = JsonValue::make_obj();
    obj.set("type", JsonValue::make_str(g.prefabs[g.sel_prefab].id));
    obj.set("x", JsonValue::make_num(x, false));
    obj.set("z", JsonValue::make_num(z, false));
    obj.set("rot", JsonValue::make_num(g.place_rot, false));
    g.objects->arr.push_back(std::move(obj));
    g.dirty = true;

    char buf[128];
    std::snprintf(buf, sizeof(buf), "Gesetzt: %s bei %.1f/%.1f, Drehung %.0f Grad",
                  g.prefabs[g.sel_prefab].name.c_str(), x, z,
                  g.place_rot * 180.0 / 3.14159265);
    core::log_info(buf);
    sync_object_list();
}

void delete_selected() {
    if (g.sel_obj < 0 || !g.objects || static_cast<size_t>(g.sel_obj) >= g.objects->arr.size()) return;
    if (!resolve_object_edits()) return;
    cancel_object_drag();
    push_undo("Objekt gelöscht");
    g.objects->arr.erase(g.objects->arr.begin() + g.sel_obj);
    g.dirty = true;
    core::log_info("Objekt gelöscht");
    select_object(-1);
}

void rotate_selected(float delta_rad) {
    if (!g.objects || g.sel_obj < 0 || static_cast<size_t>(g.sel_obj) >= g.objects->arr.size()) return;
    if (!resolve_object_edits()) return;
    const JsonValue& object = g.objects->arr[static_cast<size_t>(g.sel_obj)];
    const JsonValue* old = object.find("rot");
    if (!object.is_obj() || !object_props_field_unique(object, "rot") ||
        (old && !old->is_null() && (!old->is_num() || !std::isfinite(old->number()) ||
                                    std::fabs(old->number()) > 1000000.0))) {
        MessageBoxW(g.main, L"Die vorhandene Drehung ist ungültig oder mehrdeutig. "
                            L"Bitte zuerst im Formular prüfen.",
                    L"Objekt drehen", MB_OK | MB_ICONWARNING);
        return;
    }
    const double rot = (old ? old->number(0.0) : 0.0) + static_cast<double>(delta_rad);
    if (!std::isfinite(rot) || std::fabs(rot) > 1000000.0) {
        MessageBoxW(g.main, L"Die Drehung liegt außerhalb des darstellbaren Bereichs.",
                    L"Objekt drehen", MB_OK | MB_ICONWARNING);
        return;
    }
    cancel_object_drag();
    push_undo("Objekt gedreht");
    g.objects->arr[static_cast<size_t>(g.sel_obj)].set("rot", JsonValue::make_num(rot, false));
    g.dirty = true;
    sync_object_list();
    sync_property_fields();
    update_title();
}

void duplicate_selected() {
    if (g.sel_obj < 0 || !g.objects || static_cast<size_t>(g.sel_obj) >= g.objects->arr.size()) return;
    if (!resolve_object_edits()) return;
    const JsonValue& original = g.objects->arr[static_cast<size_t>(g.sel_obj)];
    const float snap = active_grid();
    const double offset = std::isfinite(snap) && snap > 0.0f ? snap : 0.01;
    ObjectDragEdit edit = object_duplicate_prepare(original, offset);
    if (!edit.ok || !edit.changed) {
        MessageBoxW(g.main, L"Position oder Y-/Drehungswert ist ungültig, mehrdeutig oder zu groß. "
                            L"Bitte zuerst im Formular prüfen.",
                    L"Objekt duplizieren", MB_OK | MB_ICONWARNING);
        return;
    }
    cancel_object_drag();
    push_undo("Objekt dupliziert");
    g.objects->arr.push_back(std::move(edit.value));
    g.dirty = true;
    core::log_info("Objekt dupliziert");
    select_object(static_cast<int>(g.objects->arr.size()) - 1);
}

void drop_selected_to_terrain() {
    if (g.sel_obj < 0 || !g.objects || static_cast<size_t>(g.sel_obj) >= g.objects->arr.size()) return;
    if (!resolve_object_edits()) return;
    ObjectDragEdit edit = object_drop_to_terrain_prepare(g.objects->arr[static_cast<size_t>(g.sel_obj)]);
    if (!edit.ok) {
        MessageBoxW(g.main, L"Das Objekt enthält ungültige oder mehrdeutige Positionswerte.",
                    L"Auf Gelände absetzen", MB_OK | MB_ICONWARNING);
        return;
    }
    if (!edit.changed) { status_mode(L"Objekt liegt bereits auf dem Gelände"); return; }
    cancel_object_drag();
    push_undo("Objekt auf Gelände abgesetzt");
    g.objects->arr[static_cast<size_t>(g.sel_obj)] = std::move(edit.value);
    g.dirty = true;
    sync_object_list();
    sync_property_fields();
    update_title();
    status_mode(L"Auf Gelände abgesetzt (Y-Versatz entfernt)");
}

void finish_area_selection() {
    if (!g.area_selecting) return;
    g.area_selecting = false;
    if (GetCapture() == g.view) ReleaseCapture();
    const MapAreaRect rect = map_area_rect(g.area_anchor_x, g.area_anchor_z,
                                           g.area_current_x, g.area_current_z);
    g.area_selection = map_area_select(g.map_root, rect);
    wchar_t buf[128];
    std::swprintf(buf, 128, L"Bereich: %d Objekte, %d Events/NPCs (Entf löscht, Strg+D dupliziert Objekte)",
                  static_cast<int>(g.area_selection.objects.size()),
                  static_cast<int>(g.area_selection.markers.size()));
    status_mode(buf);
}

void duplicate_area_selection() {
    if (g.area_selection.empty()) return;
    if (g.area_selection.objects.empty()) {
        status_mode(L"Im Bereich sind keine Objekte zum Duplizieren");
        return;
    }
    if (!resolve_object_edits() || !g.objects || !g.objects->is_arr()) return;
    const float snap = active_grid();
    const double offset = snap > 0.0f ? snap : 0.01;
    std::vector<JsonValue> copies;
    for (int index : g.area_selection.objects) {
        if (index < 0 || static_cast<std::size_t>(index) >= g.objects->arr.size()) {
            status_mode(L"Bereichsauswahl ist veraltet — bitte erneut aufziehen");
            return;
        }
        ObjectDragEdit edit = object_duplicate_prepare(g.objects->arr[static_cast<std::size_t>(index)], offset);
        if (!edit.ok || !edit.changed) {
            status_mode(L"Duplizieren abgebrochen: ein Objekt im Bereich ist ungültig");
            return;
        }
        copies.push_back(std::move(edit.value));
    }
    cancel_object_drag();
    push_undo("Bereich dupliziert");
    for (JsonValue& copy : copies) g.objects->arr.push_back(std::move(copy));
    g.dirty = true;
    g.area_selection = {};
    g.sel_obj = -1;
    sync_object_list();
    sync_property_fields();
    update_title();
    wchar_t buf[64];
    std::swprintf(buf, 64, L"%d Objekte dupliziert (ein Strg+Z)", static_cast<int>(copies.size()));
    status_mode(buf);
}

void delete_area_selection() {
    if (g.area_selection.empty()) return;
    if (!resolve_object_edits()) return;
    if (!g.area_selection.markers.empty() && !resolve_event_editor()) return;

    bool any_valid = false;
    if (g.objects && g.objects->is_arr()) {
        for (int index : g.area_selection.objects)
            if (index >= 0 && static_cast<std::size_t>(index) < g.objects->arr.size()) any_valid = true;
    }
    for (const MapAreaMarkerRef& marker : g.area_selection.markers)
        if (map_marker_item(g.map_root, marker.kind, marker.index)) any_valid = true;
    if (!any_valid) { status_mode(L"Bereichsauswahl ist veraltet — bitte erneut aufziehen"); return; }

    cancel_object_drag();
    if (event_editor_open()) close_event_editor(); // keine Auswahl auf gelöschte Events
    const std::string before = json_write(g.map_root);
    int removed = 0;
    if (g.objects && g.objects->is_arr()) {
        std::vector<int> indices = g.area_selection.objects;
        std::sort(indices.begin(), indices.end(), std::greater<int>());
        for (int index : indices) {
            if (index >= 0 && static_cast<std::size_t>(index) < g.objects->arr.size()) {
                g.objects->arr.erase(g.objects->arr.begin() + index);
                ++removed;
            }
        }
    }
    std::vector<MapAreaMarkerRef> markers = g.area_selection.markers;
    std::sort(markers.begin(), markers.end(),
              [](const MapAreaMarkerRef& a, const MapAreaMarkerRef& b) { return a.index > b.index; });
    for (const MapAreaMarkerRef& marker : markers)
        if (map_marker_remove(g.map_root, marker.kind, marker.index)) ++removed;
    if (removed == 0) return;
    push_undo_text("Bereich gelöscht", before);
    g.objects = g.map_root.find("objects");
    g.area_selection = {};
    g.sel_obj = -1;
    g.marker_selection = {};
    g.dirty = true;
    sync_object_list();
    sync_property_fields();
    update_title();
    wchar_t buf[80];
    std::swprintf(buf, 80, L"Bereich gelöscht: %d Elemente (ein Strg+Z)", removed);
    status_mode(buf);
}

void copy_area_selection() {
    if (g.area_selection.empty()) { status_mode(L"Keine Bereichsauswahl zum Kopieren"); return; }
    if (!map_area_copy(g.area_clipboard, g.map_root, g.area_selection)) {
        status_mode(L"Der Bereich enthält keine kopierbaren Objekte oder Events");
        return;
    }
    g.event_clipboard.clear(); // die zuletzt kopierte Auswahl hat Vorrang
    wchar_t buf[96];
    std::swprintf(buf, 96, L"Bereich kopiert: %d Elemente (Strg+V einfügen)", g.area_clipboard.count());
    status_mode(buf);
}

void cut_area_selection() {
    if (g.area_selection.empty()) { status_mode(L"Keine Bereichsauswahl zum Ausschneiden"); return; }
    // NPCs gehören bewusst nicht zur Bereichsablage. Sie beim Ausschneiden
    // trotzdem zu löschen würde sie ohne Kopie aus der Karte entfernen.
    for (const MapAreaMarkerRef& marker : g.area_selection.markers) {
        if (marker.kind == MapMarkerKind::Npc) {
            status_mode(L"Ausschneiden abgebrochen: Der Bereich enthält NPCs (bitte einzeln verschieben)");
            return;
        }
    }
    if (!map_area_copy(g.area_clipboard, g.map_root, g.area_selection)) {
        status_mode(L"Der Bereich enthält keine kopierbaren Objekte oder Events");
        return;
    }
    g.event_clipboard.clear();
    delete_area_selection();
}

void paste_area_selection() {
    if (!g.area_clipboard.has_value()) { status_mode(L"Keine Bereichskopie in der Ablage"); return; }
    if (!resolve_object_edits() || !resolve_event_editor()) return;
    const float snap = active_grid();
    const double raw_x = g.hover_valid ? g.hover_pos.x : g.cam_pos.x;
    const double raw_z = g.hover_valid ? g.hover_pos.z : g.cam_pos.z;
    const double tx = snap > 0.0f ? std::round(raw_x / snap) * snap : raw_x;
    const double tz = snap > 0.0f ? std::round(raw_z / snap) * snap : raw_z;
    cancel_object_drag();
    const std::string before = json_write(g.map_root);
    const MapAreaPasteResult result = map_area_paste(g.map_root, g.area_clipboard, tx, tz);
    if (!result.ok) { status_mode(L"Einfügen abgebrochen — Karte und Verlauf blieben unverändert"); return; }
    push_undo_text("Bereich eingefügt", before);
    g.objects = g.map_root.find("objects"); // map_area_paste ersetzt den JSON-Baum
    g.dirty = true;
    g.area_selection = {};
    g.sel_obj = -1;
    g.marker_selection = {};
    sync_object_list();
    sync_property_fields();
    if (event_editor_open()) ev_refresh();
    update_title();
    wchar_t buf[96];
    std::swprintf(buf, 96, L"Bereich eingefügt: %d Objekte, %d Events (ein Strg+Z)",
                  result.objects, result.events);
    status_mode(buf);
}

bool apply_property_fields(bool refresh_list) {
    if (!g.objects || g.sel_obj < 0 || static_cast<size_t>(g.sel_obj) >= g.objects->arr.size()) return false;
    HWND owner = GetActiveWindow();
    if (!owner) owner = g.main;
    const JsonValue& object = g.objects->arr[static_cast<size_t>(g.sel_obj)];
    ObjectPropsForm after;
    HWND invalid = nullptr;
    if (!object_current_form(after, &invalid)) {
        data_prompt(owner, L"Das Feld enthält ungültiges Unicode oder konnte nicht vollständig gelesen werden.",
                    L"Objekteigenschaften", MB_OK | MB_ICONWARNING);
        if (invalid) { SetForegroundWindow(g.main); SetFocus(invalid); }
        return false;
    }
    ObjectPropsEdit edit = object_props_prepare(object, g.object_form, after);
    if (!edit.ok) {
        const std::string message = (edit.field.empty() ? std::string() : edit.field + ": ") + edit.error;
        data_prompt(owner, utf8_to_wide(message).c_str(), L"Objekteigenschaften", MB_OK | MB_ICONWARNING);
        HWND field = edit.field == "x" ? g.ed_x : edit.field == "z" ? g.ed_z
                   : edit.field == "rotation" ? g.ed_rot : edit.field == "material" ? g.ed_tex : nullptr;
        if (field) { SetForegroundWindow(g.main); SetFocus(field); }
        return false;
    }
    if (edit.changed && edit.replaces_invalid && data_prompt(
            owner, L"Diese Änderung ersetzt fehlerhafte oder nicht darstellbare Altdaten. Fortfahren?",
            L"Objekteigenschaften", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return false;
    if (edit.changed) {
        cancel_object_drag();
        push_undo("Objekt-Eigenschaften geändert");
        g.objects->arr[static_cast<size_t>(g.sel_obj)] = std::move(edit.value);
        g.dirty = true;
        if (refresh_list) sync_object_list();
        update_title();
    }
    sync_property_fields();
    return true;
}

// ------------------------------------------------------------
//  Picking: Strahl aus Kamera + Pixel, Terrain- und Objekt-Treffer
// ------------------------------------------------------------
math::Vec3 cam_forward() {
    return editor_camera_forward(g.cam_top_down, g.cam_yaw, g.cam_pitch);
}

math::Vec3 cam_up() {
    return editor_camera_up(g.cam_top_down);
}

EditorViewRay camera_ray(float ndc_x, float ndc_y, float aspect) {
    return editor_view_ray(g.cam_top_down, g.cam_pos, g.cam_yaw, g.cam_pitch,
                           g.cam_ortho_height, ndc_x, ndc_y, aspect);
}

// Ray-March übers Gelände (wie der alte Editor.terrain_hit).
bool terrain_hit(const math::Vec3& eye, const math::Vec3& dir, math::Vec3& out) {
    // Kein fiktiver Nullboden zum Malen/Picken, wenn die Vorschau ausfiel.
    if (!g.terrain || !g.terrain->ready()) return false;
    const float max_t = 400.0f;
    float t_prev = 0.0f;
    float d_prev = eye.y - base_y_at(eye.x, eye.z);
    for (float t = 0.5f; t < max_t; t += 0.5f) {
        const math::Vec3 p = math::add(eye, math::scale(dir, t));
        const float d = p.y - base_y_at(p.x, p.z);
        if (d <= 0.0f) {
            // Halbiere das Intervall für eine genaue Trefferstelle.
            float lo = t_prev, hi = t;
            for (int i = 0; i < 12; ++i) {
                const float mid = (lo + hi) * 0.5f;
                const math::Vec3 pm = math::add(eye, math::scale(dir, mid));
                if (pm.y - base_y_at(pm.x, pm.z) <= 0.0f) hi = mid; else lo = mid;
            }
            out = math::add(eye, math::scale(dir, hi));
            return true;
        }
        t_prev = t;
        d_prev = d;
    }
    (void)d_prev;
    return false;
}

void set_camera_top_down(bool enabled) {
    if (g.cam_top_down == enabled) return;
    cancel_object_drag();
    if (enabled) {
        g.perspective_cam_pos = g.cam_pos;
        g.perspective_cam_yaw = g.cam_yaw;
        g.perspective_cam_pitch = g.cam_pitch;
        // Moeglichst denselben Kartenpunkt behalten: Bildschirmmitte der alten
        // Perspektive auf das Gelände projizieren, nicht einfach die Kameraposition.
        math::Vec3 center{g.cam_pos.x, 0.0f, g.cam_pos.z};
        const EditorViewRay middle = editor_view_ray(false, g.cam_pos, g.cam_yaw, g.cam_pitch,
                                                      g.cam_ortho_height, 0.0f, 0.0f, 1.0f);
        math::Vec3 hit{};
        if (terrain_hit(middle.origin, middle.direction, hit)) center = hit;
        g.cam_top_down = true;
        g.cam_ortho_height = editor_ortho_height(g.cam_ortho_height);
        g.cam_pos = math::Vec3{center.x, center.y + 200.0f, center.z};
        g.cam_yaw = 0.0f;
        g.cam_pitch = -math::PI * 0.5f;
        status_mode(L"Draufsicht: W/A/S/D oder rechte Maustaste = verschieben, Rad = Zoom, F = Auswahl");
    } else {
        g.cam_top_down = false;
        g.cam_pos = g.perspective_cam_pos;
        g.cam_yaw = g.perspective_cam_yaw;
        g.cam_pitch = g.perspective_cam_pitch;
        status_mode(L"Perspektive wiederhergestellt");
    }
    sync_top_down_menu();
}

// Ray-AABB im Objektraum (Slab-Methode); rot = Drehung um die Hochachse.
bool ray_box(const math::Vec3& eye, const math::Vec3& dir,
             const math::Vec3& center, const math::Vec3& half, float rot,
             float& out_t) {
    // Strahl in den lokalen Raum drehen (-rot um Y).
    const float c = std::cos(-rot), s = std::sin(-rot);
    const math::Vec3 o = math::sub(eye, center);
    const math::Vec3 l_o{ o.x * c + o.z * s, o.y, -o.x * s + o.z * c };
    const math::Vec3 l_d{ dir.x * c + dir.z * s, dir.y, -dir.x * s + dir.z * c };

    float tmin = -1e9f, tmax = 1e9f;
    const float* lo = &l_o.x;
    const float* ld = &l_d.x;
    const float* lh = &half.x;
    for (int a = 0; a < 3; ++a) {
        if (std::fabs(ld[a]) < 1e-8f) {
            if (std::fabs(lo[a]) > lh[a]) return false;
            continue;
        }
        float t1 = (-lh[a] - lo[a]) / ld[a];
        float t2 = ( lh[a] - lo[a]) / ld[a];
        if (t1 > t2) std::swap(t1, t2);
        tmin = std::max(tmin, t1);
        tmax = std::min(tmax, t2);
        if (tmin > tmax) return false;
    }
    if (tmax < 0.0f) return false;
    out_t = tmin > 0.0f ? tmin : tmax;
    return true;
}

// Nächstes Objekt unter dem Strahl (Teil-Kästen im Objektraum).
int object_hit(const math::Vec3& eye, const math::Vec3& dir, float& out_t) {
    int best = -1;
    float best_t = 1e9f;
    if (!g.objects) return -1;
    for (int i = 0; i < static_cast<int>(g.objects->arr.size()); ++i) {
        if (!object_viewable(i)) continue;
        const Prefab* pre = prefab_of(obj_type(i));
        if (!pre) continue;
        const float x = obj_number(i, "x", 0);
        const float z = obj_number(i, "z", 0);
        const float rot = obj_number(i, "rot", 0);
        const float by = base_y_at(x, z) + obj_number(i, "y", 0);
        for (const PrefabPart& part : pre->parts) {
            const float cd = std::cos(rot), sd = std::sin(rot);
            const float dx = part.d.x, dz = part.d.z;
            const math::Vec3 center{ x + dx * cd + dz * sd,
                                     by + part.d.y,
                                     z - dx * sd + dz * cd };
            float t = 0.0f;
            if (ray_box(eye, dir, center, math::scale(part.s, 0.5f), rot, t) && t < best_t) {
                best_t = t;
                best = i;
            }
        }
    }
    out_t = best_t;
    return best;
}

// Erst beim Laden bzw. Setzen einlesen, nicht bei jedem Renderframe. Nur der
// explizite Projektstart wird markiert; alte Kartenstarts behalten ihr Verhalten.
void refresh_project_start_marker() {
    g.project_start_visible = false;
    if (g.cur_map < 0 || static_cast<size_t>(g.cur_map) >= g.map_files.size()) return;
    std::string map_id;
    if (!playtest_map_id(g.map_files[static_cast<size_t>(g.cur_map)], map_id)) return;
    DocumentStore store;
    DocumentSnapshot snapshot;
    if (store.open(g.root, g.project_name, false, "system.json") != assets::Result::Ok ||
        store.observe(snapshot) != assets::Result::Ok || !snapshot.present) return;
    JsonValue system;
    if (!project_start_parse(snapshot.bytes, system)) return;
    g.project_start_visible = project_start_marker(system, map_id, g.project_start_x, g.project_start_z);
}

EditorViewRay view_ray(HWND view, int x, int y) {
    RECT rc{};
    GetClientRect(view, &rc);
    const float w = static_cast<float>(std::max(1, static_cast<int>(rc.right)));
    const float h = static_cast<float>(std::max(1, static_cast<int>(rc.bottom)));
    return camera_ray(2.0f * static_cast<float>(x) / w - 1.0f,
                      1.0f - 2.0f * static_cast<float>(y) / h, w / h);
}

// Dieselben Körpermaße wie beim Zeichnen: ein Klick wählt, erst ein echter
// Windows-Doppelklick öffnet. Andere Events oder die nächste Karte zählen nicht.
bool view_marker_hit(const EditorViewRay& ray, MapMarker& best) {
    const math::Vec3& dir = ray.direction;
    float best_t = 1e9f;
    bool found = false;
    math::Vec3 ground{};
    if (terrain_hit(ray.origin, dir, ground))
        best_t = math::dot(math::sub(ground, ray.origin), dir) + 0.1f;
    // Verdeckte Marker nicht durch ein davorliegendes sichtbares Objekt
    // hindurch öffnen. Bei gleicher Position bleibt der Marker erreichbar,
    // wenn ein sichtbarer Teil seiner Geometrie vor dem Objekt liegt.
    float object_t = 0;
    if (object_hit(ray.origin, dir, object_t) >= 0) best_t = std::min(best_t, object_t);
    // Etappe 33: Trefferrand je Modus (Events: großzügig wie XP-Ereignisebene).
    const float pad = editor_marker_pick_pad(g.layer);
    for (const MapMarker& marker : map_markers(g.map_root)) {
        const float x = static_cast<float>(marker.x), z = static_cast<float>(marker.z);
        const float y = base_y_at(x, z) + static_cast<float>(marker.y);
        const float rot = static_cast<float>(marker.rotation);
        float t = 0;
        const auto test = [&](const math::Vec3& center, math::Vec3 half, float angle) {
            half.x += pad; half.y += pad; half.z += pad;
            if (ray_box(ray.origin, dir, center, half, angle, t) && t < best_t) {
                best_t = t; best = marker; found = true;
            }
        };
        if (marker.kind == MapMarkerKind::Npc)
            test({x, y + 0.9f, z}, {0.35f, 0.9f, 0.35f}, 0);
        else if (marker.sign) {
            test({x, y + 0.65f, z}, {0.09f, 0.65f, 0.09f}, rot);
            test({x, y + 1.55f, z}, {0.675f, 0.325f, 0.075f}, rot);
        } else {
            test({x, y + 0.7f, z}, {0.45f, 0.7f, 0.45f}, 0);
        }
    }
    return found;
}

void set_project_start_at(const math::Vec3& hit) {
    if (g.cur_map < 0 || static_cast<size_t>(g.cur_map) >= g.map_files.size() ||
        !g.terrain || !g.terrain->ready()) return;
    const std::uint64_t map_epoch = g.map_epoch, project_epoch = g.project_epoch;
    const int map_index = g.cur_map;
    const std::string filename = g.map_files[static_cast<size_t>(map_index)];
    std::string map_id;
    if (!playtest_map_id(filename, map_id)) {
        data_prompt(g.main, L"Die Karte hat keine gültige Karten-ID.", L"Spielerstart", MB_OK | MB_ICONERROR);
        return;
    }
    int matches = 0;
    for (const auto& file : g.map_files) {
        std::string id;
        if (playtest_map_id(file, id) && id == map_id) ++matches;
    }
    if (matches != 1) {
        data_prompt(g.main, L"Diese Karten-ID ist mehrdeutig. Bitte die doppelten Kartendateien prüfen.",
                    L"Spielerstart", MB_OK | MB_ICONERROR);
        return;
    }
    double x = 0, z = 0;
    const double start_grid = active_grid() > 0.0f ? active_grid() : 0.01;
    if (!map_start_point(hit.x, hit.z, start_grid, g.terrain->width(), g.terrain->height(), x, z)) {
        data_prompt(g.main, L"Bitte eine Position innerhalb des sichtbaren Geländes wählen.",
                    L"Spielerstart", MB_OK | MB_ICONWARNING);
        return;
    }
    if (blocked_zone_at(static_cast<float>(x), static_cast<float>(z)) &&
        data_prompt(g.main, L"Der Start liegt in einer gesperrten Zone; der Spieler kann dort feststecken. Trotzdem setzen?",
                    L"Spielerstart", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    if (g.project_epoch != project_epoch || g.map_epoch != map_epoch || g.cur_map != map_index ||
        static_cast<size_t>(map_index) >= g.map_files.size() || g.map_files[static_cast<size_t>(map_index)] != filename) return;

    DocumentStore store;
    DocumentSnapshot snapshot;
    DocumentRecovery recovery;
    assets::Result result = store.open(g.root, g.project_name, false, "system.json");
    if (result == assets::Result::Ok) result = store.observe(snapshot);
    if (result == assets::Result::Ok && !snapshot.present) result = assets::Result::Missing;
    if (result != assets::Result::Ok) {
        document_result_notice(g.main, L"Spielerstart nicht gespeichert", result, recovery, g.project_dir);
        return;
    }
    JsonValue system;
    if (!project_start_parse(snapshot.bytes, system)) {
        data_prompt(g.main, L"system.json ist nicht als gültiges Projektobjekt lesbar. Die Datei bleibt unverändert.",
                    L"Spielerstart", MB_OK | MB_ICONERROR);
        return;
    }
    const ProjectStartEdit edit = project_start_prepare(system, map_id, x, z);
    if (!edit.ok) {
        data_prompt(g.main, utf8_to_wide(edit.error).c_str(), L"Spielerstart", MB_OK | MB_ICONERROR);
        return;
    }
    if (edit.changed) result = store.save(snapshot, json_write(edit.value), recovery);
    if (result != assets::Result::Ok) {
        document_result_notice(g.main, L"Spielerstart nicht gespeichert", result, recovery, g.project_dir);
        return;
    }
    g.project_start_x = x; g.project_start_z = z; g.project_start_visible = true;
    status_mode(L"Projekt-Spielerstart gesetzt und gespeichert");
    core::log_info("Spielerstart gespeichert: " + map_id + " @ " + std::to_string(x) + ", " + std::to_string(z));
    document_result_notice(g.main, L"Spielerstart gespeichert", result, recovery, g.project_dir);
}

void show_view_context(HWND h, POINT screen) {
    if (!g.ctx_view || g.data_prompt_active || g.props_dlg) return;
    POINT client = screen;
    ScreenToClient(h, &client);
    RECT rc{}; GetClientRect(h, &rc);
    const bool in_view = client.x >= 0 && client.y >= 0 && client.x < rc.right && client.y < rc.bottom;
    math::Vec3 hit{};
    const EditorViewRay ray = view_ray(h, client.x, client.y);
    const bool ground = in_view && terrain_hit(ray.origin, ray.direction, hit) &&
        g.terrain && g.terrain->ready() && std::fabs(hit.x) <= g.terrain->width() * 0.5f &&
        std::fabs(hit.z) <= g.terrain->height() * 0.5f;
    // B4: Ein Treffer auf einen Event-/NPC-Marker - oder die Ereignisebene auf
    // freiem Boden - öffnet das Event-Kontextmenü statt des Objektmenüs.
    MapMarker marker;
    const bool marker_hit = in_view && view_marker_hit(ray, marker);
    if (marker_hit || (g.layer == EditorLayer::Events && ground)) {
        show_marker_context(h, screen, marker_hit ? &marker : nullptr, ground, hit);
        return;
    }
    EnableMenuItem(g.ctx_view, ID_CTX_PLAYER_START, MF_BYCOMMAND | (ground ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(g.ctx_view, ID_CTX_PLACE, MF_BYCOMMAND | (ground ? MF_ENABLED : MF_GRAYED));
    for (const int id : {ID_CTX_FOCUS, ID_CTX_DUP, ID_CTX_DROP_TERRAIN, ID_CTX_DEL})
        EnableMenuItem(g.ctx_view, id, MF_BYCOMMAND | (object_viewable(g.sel_obj) ? MF_ENABLED : MF_GRAYED));
    const std::uint64_t epoch = g.map_epoch, project = g.project_epoch;
    const UINT cmd = TrackPopupMenu(g.ctx_view, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
                                    screen.x, screen.y, 0, g.main, nullptr);
    if (!cmd || epoch != g.map_epoch || project != g.project_epoch || g.data_prompt_active || g.props_dlg) return;
    if (cmd == ID_CTX_PLAYER_START && ground) set_project_start_at(hit);
    else if (cmd == ID_CTX_PLACE && ground) {
        set_mode(1);
        place_object(hit.x, hit.z);
        update_title();
    } else if (cmd != ID_CTX_PLAYER_START && cmd != ID_CTX_PLACE)
        SendMessageW(g.main, WM_COMMAND, cmd, 0);
}

// ------------------------------------------------------------
//  Win32: Steuerelemente und Fenster
// ------------------------------------------------------------
void apply_font(HWND h) {
    SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(g.main_font ? g.main_font : g.font), TRUE);
}

HWND make_control(const wchar_t* cls, const wchar_t* text, DWORD style,
                  int x, int y, int w, int h, int id, HWND parent = nullptr) {
    HWND ctrl = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                                x, y, w, h, parent ? parent : g.main,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                GetModuleHandleW(nullptr), nullptr);
    apply_font(ctrl);
    return ctrl;
}

void renderer_resize(int w, int h);

void renderer_resize(int w, int h) {
    if (!g.renderer) return;
    static int last_w = -1, last_h = -1;
    if (w != last_w || h != last_h) {
        last_w = w;
        last_h = h;
        core::log_info("Viewport: " + std::to_string(w) + " x " + std::to_string(h));
    }
    if (w > 0 && h > 0) g.renderer->resize(w, h);
}

// ============================================================================
//  Etappe 17h: Werkzeugleiste mit prozeduralen Icons.
//
//  Die Icons werden zur Laufzeit mit GDI in 16x16-Bitmaps gezeichnet (wie die
//  Texturen/Sounds komplett im Code, kein Ressourcen-File). Die Buttons
//  schicken dieselben IDs wie das Menü (WM_COMMAND), deshalb verteilt sich
//  nichts doppelt.
// ============================================================================

// Die Zeichner verwenden 16x16 logische Einheiten; GDI skaliert die Formen
// für die tatsächliche Monitor-DPI. Die Icon-Maske muss monochrom sein.
HICON make_toolbar_icon(void (*draw)(HDC), int size) {
    // Etappe 31: 32-Bit-DIB mit Alphakanal statt weißem, deckendem Kasten.
    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = size;
    bi.bmiHeader.biHeight = -size; // oben beginnend
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HBITMAP mask = CreateBitmap(size, size, 1, 1, nullptr);
    if (!screen || !mem || !bmp || !bits || !mask) {
        if (bmp) DeleteObject(bmp);
        if (mask) DeleteObject(mask);
        if (mem) DeleteDC(mem);
        if (screen) ReleaseDC(nullptr, screen);
        return nullptr;
    }
    HGDIOBJ old = SelectObject(mem, bmp);
    RECT rc{ 0, 0, size, size };
    HBRUSH key = CreateSolidBrush(RGB(255, 0, 255)); // ICON_KEY_COLOR
    FillRect(mem, &rc, key);
    DeleteObject(key);
    SetMapMode(mem, MM_ANISOTROPIC);
    SetWindowExtEx(mem, 16, 16, nullptr);
    SetViewportExtEx(mem, size, size, nullptr);
    draw(mem);
    GdiFlush();
    SelectObject(mem, old);
    icon_key_to_alpha(static_cast<std::uint32_t*>(bits), static_cast<std::size_t>(size) * size);

    // Bei 32-Bit-Farbbitmaps mit Alpha bestimmt der Alphakanal die
    // Durchsicht; die Maske bleibt eine leere (schwarze) Pflichtangabe.
    HDC mask_dc = CreateCompatibleDC(screen);
    if (!mask_dc) {
        DeleteObject(bmp);
        DeleteObject(mask);
        DeleteDC(mem);
        ReleaseDC(nullptr, screen);
        return nullptr;
    }
    HGDIOBJ oldm = SelectObject(mask_dc, mask);
    FillRect(mask_dc, &rc, reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
    SelectObject(mask_dc, oldm);
    DeleteDC(mask_dc);

    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmMask = mask;
    ii.hbmColor = bmp;
    HICON icon = CreateIconIndirect(&ii);

    DeleteObject(bmp);
    DeleteObject(mask);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
    return icon;
}

// Zeichen-Helfer für die einzelnen Icons.
namespace ico {

void new_map(HDC dc) {           // Neue Karte
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(60, 85, 115));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH paper = CreateSolidBrush(RGB(240, 246, 252));
    HGDIOBJ ob = SelectObject(dc, paper);
    Rectangle(dc, 2, 1, 12, 14);
    MoveToEx(dc, 4, 4, nullptr); LineTo(dc, 10, 4);
    MoveToEx(dc, 4, 6, nullptr); LineTo(dc, 9, 6);
    HPEN plus = CreatePen(PS_SOLID, 2, RGB(45, 145, 65));
    SelectObject(dc, plus);
    MoveToEx(dc, 10, 8, nullptr); LineTo(dc, 10, 15);
    MoveToEx(dc, 7, 11, nullptr); LineTo(dc, 14, 11);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(plus);
    DeleteObject(paper);
    DeleteObject(pen);
}

void placement(HDC dc) {         // NPCs und Objekte platzieren
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(95, 55, 40));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH fill = CreateSolidBrush(RGB(215, 151, 98));
    HGDIOBJ ob = SelectObject(dc, fill);
    Ellipse(dc, 5, 1, 11, 7);
    Rectangle(dc, 4, 7, 12, 14);
    MoveToEx(dc, 8, 7, nullptr); LineTo(dc, 8, 14);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(fill);
    DeleteObject(pen);
}

void tiles(HDC dc) {             // Tileset-Editor
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(58, 90, 51));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH grass = CreateSolidBrush(RGB(122, 183, 95));
    HBRUSH earth = CreateSolidBrush(RGB(188, 156, 112));
    HGDIOBJ ob = SelectObject(dc, grass);
    Rectangle(dc, 1, 1, 8, 8);
    Rectangle(dc, 8, 8, 15, 15);
    SelectObject(dc, earth);
    Rectangle(dc, 8, 1, 15, 8);
    Rectangle(dc, 1, 8, 8, 15);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(grass);
    DeleteObject(earth);
    DeleteObject(pen);
}

void camera(HDC dc) {            // Kamera zurücksetzen
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(50, 71, 96));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH body = CreateSolidBrush(RGB(145, 175, 205));
    HGDIOBJ ob = SelectObject(dc, body);
    Rectangle(dc, 1, 4, 15, 13);
    Rectangle(dc, 4, 2, 9, 5);
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    Ellipse(dc, 5, 5, 12, 12);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(body);
    DeleteObject(pen);
}

void diskette(HDC dc) {          // Speichern
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(40, 70, 110));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(70, 120, 180));
    HGDIOBJ ob = SelectObject(dc, br);
    Rectangle(dc, 2, 2, 14, 14);
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    Rectangle(dc, 5, 2, 11, 7);
    SelectObject(dc, br);
    Rectangle(dc, 4, 8, 12, 13);
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    Rectangle(dc, 5, 4, 10, 5);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(pen);
    DeleteObject(br);
}

void props(HDC dc) {             // Karten-Eigenschaften (Zahnrad)
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(110, 110, 110));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(190, 190, 190));
    HGDIOBJ ob = SelectObject(dc, br);
    Ellipse(dc, 4, 4, 13, 13);
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    Ellipse(dc, 6, 6, 11, 11);
    for (int a = 0; a < 8; ++a) {
        const double w = a * 0.7854 + 0.3927;
        const int x = static_cast<int>(8.5 + std::cos(w) * 6.5);
        const int y = static_cast<int>(8.5 + std::sin(w) * 6.5);
        MoveToEx(dc, x, y, nullptr);
        LineTo(dc, static_cast<int>(8.5 + std::cos(w) * 8.0),
               static_cast<int>(8.5 + std::sin(w) * 8.0));
    }
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(pen);
    DeleteObject(br);
}

void events(HDC dc) {            // Event-Editor (Blitz/Kommandokette)
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(150, 90, 20));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(255, 200, 60));
    HGDIOBJ ob = SelectObject(dc, br);
    POINT bolt[] = { {10, 1}, {4, 9}, {8, 9}, {6, 15}, {13, 6}, {9, 6}, {11, 1} };
    Polygon(dc, bolt, 7);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(pen);
    DeleteObject(br);
}

void scripts(HDC dc) {           // Script-Editor (Blatt mit Zeilen)
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(60, 100, 60));
    HGDIOBJ op = SelectObject(dc, pen);
    Rectangle(dc, 3, 1, 13, 15);
    MoveToEx(dc, 5, 4, nullptr);  LineTo(dc, 11, 4);
    MoveToEx(dc, 5, 7, nullptr);  LineTo(dc, 11, 7);
    MoveToEx(dc, 5, 10, nullptr); LineTo(dc, 10, 10);
    SelectObject(dc, op);
    DeleteObject(pen);
}

void materials(HDC dc) {         // Materialbase (gemusterter Würfel)
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(60, 60, 60));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(120, 90, 60));
    HGDIOBJ ob = SelectObject(dc, br);
    Rectangle(dc, 2, 5, 14, 14);
    SelectObject(dc, GetStockObject(DKGRAY_BRUSH));
    Rectangle(dc, 4, 2, 12, 5);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(pen);
    DeleteObject(br);
}

void database(HDC dc) {          // Datenbank (Held + Karte)
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(90, 60, 120));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(180, 150, 220));
    HGDIOBJ ob = SelectObject(dc, br);
    Rectangle(dc, 2, 3, 14, 13);
    Rectangle(dc, 2, 12, 14, 13);   // Korpus
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    Ellipse(dc, 3, 1, 7, 5);       // Kopf
    Rectangle(dc, 4, 4, 6, 9);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(pen);
    DeleteObject(br);
}

void speaker(HDC dc) {           // Sound-Test (Lautsprecher)
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(30, 90, 30));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(110, 190, 110));
    HGDIOBJ ob = SelectObject(dc, br);
    POINT spk[] = { {2, 6}, {5, 6}, {9, 2}, {9, 14}, {5, 10}, {2, 10} };
    Polygon(dc, spk, 6);
    MoveToEx(dc, 11, 5, nullptr);
    LineTo(dc, 11, 11);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(pen);
    DeleteObject(br);
}

void playtest(HDC dc) {          // Playtest (grünes Dreieck)
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(20, 90, 20));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(80, 200, 80));
    HGDIOBJ ob = SelectObject(dc, br);
    POINT tri[] = { {4, 2}, {14, 8}, {4, 14} };
    Polygon(dc, tri, 3);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(pen);
    DeleteObject(br);
}

// Etappe 32: Rückgängig/Wiederholen als gebogene Pfeile.
static void undo_arrow(HDC dc, bool mirrored) {
    HPEN pen = CreatePen(PS_SOLID, 2, RGB(40, 90, 160));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(40, 90, 160));
    HGDIOBJ ob = SelectObject(dc, br);
    auto x = [mirrored](int v) { return mirrored ? 16 - v : v; };
    // Bogen von rechts unten nach links oben, Pfeilspitze links.
    MoveToEx(dc, x(13), 13, nullptr);
    LineTo(dc, x(13), 9);
    LineTo(dc, x(11), 6);
    LineTo(dc, x(6), 6);
    POINT head[] = { {x(2), 6}, {x(6), 2}, {x(6), 10} };
    Polygon(dc, head, 3);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(br);
    DeleteObject(pen);
}
void undo(HDC dc) { undo_arrow(dc, false); }
void redo(HDC dc) { undo_arrow(dc, true); }

// Etappe 31: Modus-Knöpfe wie die XP-Ebenenleiste.
void layer_terrain(HDC dc) {     // Gelände: grüner Hügel auf Erdboden
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(50, 90, 40));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH earth = CreateSolidBrush(RGB(170, 130, 85));
    HBRUSH grass = CreateSolidBrush(RGB(110, 180, 80));
    HGDIOBJ ob = SelectObject(dc, earth);
    Rectangle(dc, 1, 11, 15, 15);
    SelectObject(dc, grass);
    POINT hill[] = { {1, 12}, {5, 5}, {8, 8}, {11, 3}, {15, 12} };
    Polygon(dc, hill, 5);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(grass);
    DeleteObject(earth);
    DeleteObject(pen);
}

void layer_objects(HDC dc) {     // Objekte: Holzkiste in Schrägansicht
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(95, 60, 30));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH front = CreateSolidBrush(RGB(200, 145, 80));
    HBRUSH top = CreateSolidBrush(RGB(230, 185, 120));
    HGDIOBJ ob = SelectObject(dc, top);
    POINT lid[] = { {2, 5}, {6, 2}, {14, 2}, {10, 5} };
    Polygon(dc, lid, 4);
    SelectObject(dc, front);
    Rectangle(dc, 2, 5, 11, 14);
    POINT side[] = { {10, 5}, {14, 2}, {14, 11}, {10, 14} };
    Polygon(dc, side, 4);
    MoveToEx(dc, 2, 9, nullptr); LineTo(dc, 11, 9);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(top);
    DeleteObject(front);
    DeleteObject(pen);
}

void layer_events(HDC dc) {      // Events: blauer Würfel wie XP-Ereignisebene
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(25, 55, 120));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH light = CreateSolidBrush(RGB(120, 170, 240));
    HBRUSH mid = CreateSolidBrush(RGB(70, 125, 215));
    HBRUSH dark = CreateSolidBrush(RGB(40, 85, 170));
    HGDIOBJ ob = SelectObject(dc, light);
    POINT top_face[] = { {8, 1}, {15, 4}, {8, 7}, {1, 4} };
    Polygon(dc, top_face, 4);
    SelectObject(dc, mid);
    POINT left_face[] = { {1, 4}, {8, 7}, {8, 15}, {1, 12} };
    Polygon(dc, left_face, 4);
    SelectObject(dc, dark);
    POINT right_face[] = { {8, 7}, {15, 4}, {15, 12}, {8, 15} };
    Polygon(dc, right_face, 4);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(dark);
    DeleteObject(mid);
    DeleteObject(light);
    DeleteObject(pen);
}

// Etappe 37: echte Werkzeug-Symbole in der Toolbar. Sie schalten dieselben
// Modi wie die Text-Radios in der Palette, sind aber wie XP direkt erreichbar.
void tool_place(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(35, 105, 60));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(100, 200, 125));
    HGDIOBJ ob = SelectObject(dc, br);
    Rectangle(dc, 3, 7, 12, 14);
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    Rectangle(dc, 6, 9, 9, 12);
    SelectObject(dc, br);
    MoveToEx(dc, 8, 1, nullptr); LineTo(dc, 8, 7);
    MoveToEx(dc, 5, 4, nullptr); LineTo(dc, 11, 4);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(br);
    DeleteObject(pen);
}

void tool_select(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(30, 50, 80));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(205, 225, 245));
    HGDIOBJ ob = SelectObject(dc, br);
    POINT arrow[] = { {2, 1}, {2, 13}, {5, 10}, {7, 15}, {9, 14}, {7, 9}, {12, 9} };
    Polygon(dc, arrow, 7);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(br);
    DeleteObject(pen);
}

void tool_move(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 2, RGB(30, 70, 110));
    HGDIOBJ op = SelectObject(dc, pen);
    MoveToEx(dc, 8, 1, nullptr); LineTo(dc, 8, 15);
    MoveToEx(dc, 1, 8, nullptr); LineTo(dc, 15, 8);
    MoveToEx(dc, 8, 1, nullptr); LineTo(dc, 5, 4);
    MoveToEx(dc, 8, 1, nullptr); LineTo(dc, 11, 4);
    MoveToEx(dc, 8, 15, nullptr); LineTo(dc, 5, 12);
    MoveToEx(dc, 8, 15, nullptr); LineTo(dc, 11, 12);
    MoveToEx(dc, 1, 8, nullptr); LineTo(dc, 4, 5);
    MoveToEx(dc, 1, 8, nullptr); LineTo(dc, 4, 11);
    MoveToEx(dc, 15, 8, nullptr); LineTo(dc, 12, 5);
    MoveToEx(dc, 15, 8, nullptr); LineTo(dc, 12, 11);
    SelectObject(dc, op);
    DeleteObject(pen);
}

// B2: Zeichenwerkzeuge (XP: Stift/Rechteck/Ellipse).
void shape_pen(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(40, 55, 70));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH body = CreateSolidBrush(RGB(225, 195, 90));
    HGDIOBJ ob = SelectObject(dc, body);
    POINT shaft[] = { {9, 2}, {14, 7}, {7, 13}, {3, 9} };
    Polygon(dc, shaft, 4);
    SelectObject(dc, ob);
    DeleteObject(body);
    HBRUSH tip = CreateSolidBrush(RGB(45, 60, 75));
    ob = SelectObject(dc, tip);
    POINT point[] = { {3, 9}, {7, 13}, {2, 14} };
    Polygon(dc, point, 3);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(tip);
    DeleteObject(pen);
}

void shape_rect(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 2, RGB(35, 90, 140));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH fill = CreateSolidBrush(RGB(120, 190, 235));
    HGDIOBJ ob = SelectObject(dc, fill);
    Rectangle(dc, 2, 4, 14, 13);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(fill);
    DeleteObject(pen);
}

void shape_ellipse(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 2, RGB(120, 60, 140));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH fill = CreateSolidBrush(RGB(205, 150, 230));
    HGDIOBJ ob = SelectObject(dc, fill);
    Ellipse(dc, 1, 3, 15, 14);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(fill);
    DeleteObject(pen);
}

// XP-Füllwerkzeug: Eimer mit farbigem Tropfen, klein und klar auf 16x16.
void shape_fill(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(45, 80, 110));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH body = CreateSolidBrush(RGB(230, 195, 90));
    HGDIOBJ ob = SelectObject(dc, body);
    POINT bucket[] = { {3, 3}, {8, 3}, {7, 10}, {4, 10} };
    Polygon(dc, bucket, 4);
    SelectObject(dc, ob);
    DeleteObject(body);
    HBRUSH drop = CreateSolidBrush(RGB(80, 170, 225));
    ob = SelectObject(dc, drop);
    Ellipse(dc, 10, 9, 14, 14);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(drop);
    DeleteObject(pen);
}

void tool_paint(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(60, 45, 35));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH wood = CreateSolidBrush(RGB(160, 110, 70));
    HBRUSH tip = CreateSolidBrush(RGB(45, 145, 200));
    HGDIOBJ ob = SelectObject(dc, wood);
    Rectangle(dc, 2, 2, 6, 9);
    SelectObject(dc, tip);
    POINT brush[] = { {3, 9}, {6, 9}, {9, 15}, {1, 15} };
    Polygon(dc, brush, 4);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(tip);
    DeleteObject(wood);
    DeleteObject(pen);
}

void tool_height(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(55, 75, 45));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH hill = CreateSolidBrush(RGB(125, 180, 95));
    HGDIOBJ ob = SelectObject(dc, hill);
    POINT shape[] = { {1, 14}, {6, 6}, {9, 10}, {13, 3}, {15, 14} };
    Polygon(dc, shape, 5);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(hill);
    DeleteObject(pen);
    HPEN up = CreatePen(PS_SOLID, 2, RGB(190, 65, 55));
    HGDIOBJ ou = SelectObject(dc, up);
    MoveToEx(dc, 12, 8, nullptr); LineTo(dc, 12, 1);
    MoveToEx(dc, 12, 1, nullptr); LineTo(dc, 9, 4);
    MoveToEx(dc, 12, 1, nullptr); LineTo(dc, 15, 4);
    SelectObject(dc, ou);
    DeleteObject(up);
}

// Kartenbaum: Projektwurzel, Ordnerkarte, Blattkarte, Startkarte.
void map_root(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(95, 70, 35));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(220, 175, 95));
    HGDIOBJ ob = SelectObject(dc, br);
    Rectangle(dc, 1, 4, 15, 14);
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    Rectangle(dc, 3, 6, 7, 9);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(br);
    DeleteObject(pen);
}

void map_branch(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(90, 75, 40));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(235, 190, 100));
    HGDIOBJ ob = SelectObject(dc, br);
    POINT tab[] = { {1, 2}, {7, 2}, {9, 5}, {15, 5}, {15, 14}, {1, 14} };
    Polygon(dc, tab, 6);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(br);
    DeleteObject(pen);
}

void map_leaf(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(55, 85, 120));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(235, 244, 252));
    HGDIOBJ ob = SelectObject(dc, br);
    Rectangle(dc, 3, 1, 13, 15);
    MoveToEx(dc, 5, 5, nullptr); LineTo(dc, 11, 5);
    MoveToEx(dc, 5, 8, nullptr); LineTo(dc, 11, 8);
    MoveToEx(dc, 5, 11, nullptr); LineTo(dc, 9, 11);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(br);
    DeleteObject(pen);
}

void map_start(HDC dc) {
    map_branch(dc);
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(150, 45, 40));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(245, 95, 80));
    HGDIOBJ ob = SelectObject(dc, br);
    POINT star[] = { {11, 6}, {12, 9}, {15, 9}, {13, 11}, {14, 14}, {11, 12}, {8, 14}, {9, 11}, {7, 9}, {10, 9} };
    Polygon(dc, star, 10);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(br);
    DeleteObject(pen);
}

// B3: Ordner im Kartenbaum (geschlossen und offen) und frei wählbare
// Karten-Icons. Alle bleiben im 16x16-Raster der Bildliste.
void map_group(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(150, 115, 40));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(245, 210, 120));
    HGDIOBJ ob = SelectObject(dc, br);
    Rectangle(dc, 1, 4, 15, 14);      // Kasten
    Rectangle(dc, 1, 2, 7, 5);        // Lasche
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(br);
    DeleteObject(pen);
}

void map_group_open(HDC dc) {
    map_group(dc);
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(150, 115, 40));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(255, 235, 170));
    HGDIOBJ ob = SelectObject(dc, br);
    POINT front[] = { {3, 14}, {6, 8}, {16, 8}, {13, 14} };
    Polygon(dc, front, 4);            // aufgeklappte Vorderseite
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(br);
    DeleteObject(pen);
}

void map_dungeon(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(70, 60, 80));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(120, 110, 135));
    HGDIOBJ ob = SelectObject(dc, br);
    Rectangle(dc, 2, 3, 14, 15);
    HBRUSH dark = CreateSolidBrush(RGB(35, 30, 45));
    HGDIOBJ od = SelectObject(dc, dark);
    Ellipse(dc, 5, 7, 11, 15);        // Torbogen
    SelectObject(dc, od);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(dark);
    DeleteObject(br);
    DeleteObject(pen);
}

void map_town(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(120, 70, 45));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH wall = CreateSolidBrush(RGB(240, 225, 195));
    HGDIOBJ ow = SelectObject(dc, wall);
    Rectangle(dc, 3, 8, 13, 15);      // Haus
    HBRUSH roof = CreateSolidBrush(RGB(190, 80, 60));
    HGDIOBJ oroof = SelectObject(dc, roof);
    POINT dach[] = { {2, 8}, {8, 2}, {14, 8} };
    Polygon(dc, dach, 3);
    SelectObject(dc, oroof);
    SelectObject(dc, ow);
    SelectObject(dc, op);
    DeleteObject(roof);
    DeleteObject(wall);
    DeleteObject(pen);
}

void map_world(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(40, 80, 130));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH sea = CreateSolidBrush(RGB(120, 175, 225));
    HGDIOBJ os = SelectObject(dc, sea);
    Ellipse(dc, 1, 1, 15, 15);        // Globus
    HBRUSH land = CreateSolidBrush(RGB(110, 175, 105));
    HGDIOBJ ol = SelectObject(dc, land);
    Ellipse(dc, 4, 4, 9, 9);
    Ellipse(dc, 8, 8, 13, 12);
    SelectObject(dc, ol);
    SelectObject(dc, os);
    SelectObject(dc, op);
    DeleteObject(land);
    DeleteObject(sea);
    DeleteObject(pen);
}

// Objektliste: bekannter Typ, unbekannter Typ, Material-Override.
void object_known(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(35, 70, 110));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(105, 160, 215));
    HGDIOBJ ob = SelectObject(dc, br);
    POINT top[] = { {8, 1}, {15, 5}, {8, 9}, {1, 5} };
    Polygon(dc, top, 4);
    Rectangle(dc, 1, 5, 8, 13);
    Rectangle(dc, 8, 5, 15, 13);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(br);
    DeleteObject(pen);
}

void object_unknown(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(135, 45, 45));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(245, 225, 225));
    HGDIOBJ ob = SelectObject(dc, br);
    Rectangle(dc, 1, 1, 15, 15);
    HFONT font = CreateFontW(13, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    HGDIOBJ of = SelectObject(dc, font);
    SetTextColor(dc, RGB(170, 45, 45));
    SetBkMode(dc, TRANSPARENT);
    RECT frag{2, 1, 14, 14};
    DrawTextW(dc, L"?", 1, &frag, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, of);
    DeleteObject(font);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(br);
    DeleteObject(pen);
}

void object_override(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(35, 100, 60));
    HGDIOBJ op = SelectObject(dc, pen);
    HBRUSH br = CreateSolidBrush(RGB(105, 205, 135));
    HGDIOBJ ob = SelectObject(dc, br);
    Ellipse(dc, 2, 2, 14, 14);
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    Ellipse(dc, 5, 5, 11, 11);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(br);
    DeleteObject(pen);
}

} // namespace ico

// Etappe 37: Bildliste des Kartenbaums (eigene Icons statt reiner Text).
static HIMAGELIST g_map_tree_images = nullptr;

void map_tree_set_dpi(unsigned dpi) {
    if (!g.map_tree) return;
    const int size = std::max(1, main_layout_scale(16, dpi));
    HIMAGELIST images = ImageList_Create(size, size, ILC_COLOR32 | ILC_MASK, MapIconCount, 0);
    if (!images) return;
    void (*draws[MapIconCount])(HDC) = {
        ico::map_root, ico::map_branch, ico::map_leaf, ico::map_start,
        ico::map_group, ico::map_group_open, ico::map_dungeon, ico::map_town, ico::map_world
    };
    bool complete = true;
    for (const auto draw : draws) {
        HICON icon = make_toolbar_icon(draw, size);
        if (!icon || ImageList_AddIcon(images, icon) < 0) complete = false;
        if (icon) DestroyIcon(icon);
    }
    if (!complete) { ImageList_Destroy(images); return; }
    HIMAGELIST old = TreeView_SetImageList(g.map_tree, images, TVSIL_NORMAL);
    g_map_tree_images = images;
    if (old) ImageList_Destroy(old);
}

// Etappe 37: Bildliste der Objektliste (bekannt / unbekannt / Override).
static HIMAGELIST g_object_images = nullptr;

void object_list_set_dpi(unsigned dpi) {
    if (!g.list_objs) return;
    const int size = std::max(1, main_layout_scale(16, dpi));
    HIMAGELIST images = ImageList_Create(size, size, ILC_COLOR32 | ILC_MASK, ObjectImageCount, 0);
    if (!images) return;
    void (*draws[ObjectImageCount])(HDC) = {
        ico::object_known, ico::object_unknown, ico::object_override
    };
    bool complete = true;
    for (const auto draw : draws) {
        HICON icon = make_toolbar_icon(draw, size);
        if (!icon || ImageList_AddIcon(images, icon) < 0) complete = false;
        if (icon) DestroyIcon(icon);
    }
    if (!complete) { ImageList_Destroy(images); return; }
    HIMAGELIST old = ListView_SetImageList(g.list_objs, images, LVSIL_SMALL);
    g_object_images = images;
    if (old) ImageList_Destroy(old);
}

void marker_list_set_dpi(unsigned dpi) {
    if (!g.list_markers) return;
    const int widths[4] = {44, 120, 52, 52};
    for (int i = 0; i < 4; ++i)
        ListView_SetColumnWidth(g.list_markers, i, std::max(1, main_layout_scale(widths[i], dpi)));
}

static HWND g_toolbar = nullptr;
static HIMAGELIST g_toolbar_images = nullptr;
static int g_toolbar_h = 0;

struct ToolbarItem {
    int command;
    void (*draw)(HDC);
    const wchar_t* tip;
};

// Trennzeichen gliedern die Leiste wie in einem klassischen Karteneditor.
// Jeder sichtbare Knopf führt zu einer bereits vorhandenen Funktion.
static const ToolbarItem TOOLBAR_ITEMS[] = {
    {ID_MENU_MAPNEW,    ico::new_map,   L"Neue Karte"},
    {ID_MENU_SAVE,      ico::diskette,  L"Karte speichern (Strg+S)"},
    {0, nullptr, nullptr},
    // Etappe 32: wie XP direkt in der Leiste statt als Palettenknöpfe.
    {IDC_BTN_UNDO,      ico::undo,      L"Rückgängig (Strg+Z)"},
    {IDC_BTN_REDO,      ico::redo,      L"Wiederholen (Strg+Y)"},
    {0, nullptr, nullptr},
    // Etappe 31: Modus-Gruppe wie die XP-Ebenenknöpfe (einrastend).
    {ID_MENU_LAYER_TERRAIN, ico::layer_terrain, L"Modus Gelände – Boden malen/Höhe (XP: Ebene 1)"},
    {ID_MENU_LAYER_OBJECTS, ico::layer_objects, L"Modus Objekte – setzen/verschieben (XP: Ebene 2/3)"},
    {ID_MENU_LAYER_EVENTS, ico::layer_events, L"Modus Events (XP: Ereignisebene)"},
    {0, nullptr, nullptr},
    // Etappe 37/38: die Werkzeuge selbst sind Icons in der Leiste. Sie rasten
    // ein wie XP-Zeichenwerkzeuge; Text-Radios in der Palette gibt es nicht mehr.
    {IDC_BTN_PLACE,  ico::tool_place,  L"Setzen: Prefab an Cursorstelle platzieren"},
    {IDC_BTN_SELECT, ico::tool_select, L"Auswählen: Bereich aufziehen (Objekte/Events), Leerfläche = Rechteck"},
    {IDC_BTN_MOVE,   ico::tool_move,   L"Verschieben: Objekt oder Marker ziehen"},
    {IDC_BTN_PAINT,  ico::tool_paint,  L"Boden malen (XP: Ebene 1)"},
    {IDC_BTN_HEIGHT, ico::tool_height, L"Höhe malen (XP: Ebene 1)"},
    {0, nullptr, nullptr},
    // B2: Zeichenform wie in XP - wirkt auf Boden- und Höhenpinsel.
    {IDC_BTN_SHAPE_PEN,     ico::shape_pen,     L"Zeichnen: Stift (freier Strich)"},
    {IDC_BTN_SHAPE_RECT,    ico::shape_rect,    L"Zeichnen: Rechteck aufziehen"},
    {IDC_BTN_SHAPE_ELLIPSE, ico::shape_ellipse, L"Zeichnen: Ellipse aufziehen"},
    {IDC_BTN_SHAPE_FILL,    ico::shape_fill,    L"Zeichnen: Bodenfläche füllen (Klick = ganze Karte)"},
    {0, nullptr, nullptr},
    {ID_MENU_MAPPROPS,  ico::props,     L"Karten-Eigenschaften (F2)"},
    {ID_MENU_PLACEMENT, ico::placement, L"NPCs, Schilder und Objekte (F5)"},
    {ID_MENU_EVENTS,    ico::events,    L"Event-Editor (F6)"},
    {ID_MENU_TILESET,   ico::tiles,     L"Tileset-Editor (F7)"},
    {0, nullptr, nullptr},
    {ID_MENU_MATERIALS, ico::materials, L"Materialbase (F3)"},
    {ID_MENU_DATABASE,  ico::database,  L"Datenbank (F9)"},
    {ID_MENU_SCRIPTS,   ico::scripts,   L"Script-Editor (F11)"},
    {ID_MENU_SOUNDTEST, ico::speaker,   L"Sound-Test (F8)"},
    {0, nullptr, nullptr},
    {ID_MENU_RESETCAM,  ico::camera,    L"Kamera zurücksetzen"},
    {ID_MENU_PLAYTEST,  ico::playtest,  L"Playtest starten (F4)"},
};

int toolbar_height() {
    return g_toolbar_h;
}

// Etappe 31: Toolbar-Modusgruppe und Menü-Haken folgen g.layer.
void toolbar_sync_layer() {
    if (!g_toolbar) return;
    for (int id = ID_MENU_LAYER_TERRAIN; id <= ID_MENU_LAYER_EVENTS; ++id)
        SendMessageW(g_toolbar, TB_CHECKBUTTON, static_cast<WPARAM>(id),
                     MAKELPARAM(id == ID_MENU_LAYER_TERRAIN + static_cast<int>(g.layer) ? TRUE : FALSE, 0));
}

// Etappe 37: same Werkzeugnummer wie set_mode(); die Radios in der Palette
// werden über dieselben IDs angesprochen.
int active_editor_tool() {
    if (g.paint_mode) return 4;
    if (g.height_mode) return 5;
    if (g.move_mode) return 3;
    if (g.place_mode) return 1;
    return 2;
}

void toolbar_sync_tool() {
    if (!g_toolbar) return;
    const int active = active_editor_tool();
    const int ids[6] = {0, IDC_BTN_PLACE, IDC_BTN_SELECT, IDC_BTN_MOVE,
                        IDC_BTN_PAINT, IDC_BTN_HEIGHT};
    for (int m = 1; m <= 5; ++m)
        SendMessageW(g_toolbar, TB_CHECKBUTTON, static_cast<WPARAM>(ids[m]),
                     MAKELPARAM(m == active ? TRUE : FALSE, 0));
}

// B2: Die Formgruppe rastet ein wie die Werkzeuge (nur eine Form aktiv).
void toolbar_sync_shape() {
    if (!g_toolbar) return;
    const int ids[4] = {IDC_BTN_SHAPE_PEN, IDC_BTN_SHAPE_RECT, IDC_BTN_SHAPE_ELLIPSE,
                        IDC_BTN_SHAPE_FILL};
    const int aktiv = static_cast<int>(g.brush_shape);
    for (int i = 0; i < 4; ++i)
        SendMessageW(g_toolbar, TB_CHECKBUTTON, static_cast<WPARAM>(ids[i]),
                     MAKELPARAM(i == aktiv ? TRUE : FALSE, 0));
    if (g.menu_draw)
        CheckMenuRadioItem(g.menu_draw, IDC_BTN_SHAPE_PEN, IDC_BTN_SHAPE_FILL,
                           ids[aktiv], MF_BYCOMMAND);
}

void toolbar_set_dpi(unsigned dpi) {
    if (!g_toolbar) return;
    const int icon_size = std::max(1, main_layout_scale(16, dpi));
    HIMAGELIST images = ImageList_Create(icon_size, icon_size, ILC_COLOR32 | ILC_MASK, 24, 4);
    bool complete = images != nullptr;
    for (const ToolbarItem& item : TOOLBAR_ITEMS) {
        if (!item.draw || !complete) continue;
        HICON icon = make_toolbar_icon(item.draw, icon_size);
        if (!icon || ImageList_AddIcon(images, icon) < 0) complete = false;
        if (icon) DestroyIcon(icon);
    }
    if (complete) {
        SendMessageW(g_toolbar, TB_SETBITMAPSIZE, 0, MAKELPARAM(icon_size, icon_size));
        HIMAGELIST old = reinterpret_cast<HIMAGELIST>(
            SendMessageW(g_toolbar, TB_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(images)));
        g_toolbar_images = images;
        if (old) ImageList_Destroy(old);
    } else if (images) {
        ImageList_Destroy(images);
    }
    const int button_w = main_layout_scale(26, dpi), button_h = main_layout_scale(24, dpi);
    SendMessageW(g_toolbar, TB_SETBUTTONSIZE, 0, MAKELPARAM(button_w, button_h));
    for (size_t i = 0; i < sizeof(TOOLBAR_ITEMS) / sizeof(TOOLBAR_ITEMS[0]); ++i) {
        if (TOOLBAR_ITEMS[i].command) continue;
        TBBUTTONINFOW info{};
        info.cbSize = sizeof(info);
        info.dwMask = TBIF_BYINDEX | TBIF_SIZE;
        info.cx = static_cast<WORD>(main_layout_scale(8, dpi));
        SendMessageW(g_toolbar, TB_SETBUTTONINFOW, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(&info));
    }
    const DWORD size = static_cast<DWORD>(SendMessageW(g_toolbar, TB_GETBUTTONSIZE, 0, 0));
    g_toolbar_h = std::max(main_layout_scale(28, dpi), static_cast<int>(HIWORD(size)));
    SendMessageW(g_toolbar, TB_AUTOSIZE, 0, 0);
}

void create_toolbar(HWND parent) {
    if (g_toolbar) return;
    g_toolbar = CreateWindowExW(0, TOOLBARCLASSNAMEW, nullptr,
                                WS_CHILD | WS_VISIBLE | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS |
                                CCS_NODIVIDER | CCS_NOPARENTALIGN | CCS_NORESIZE,
                                0, 0, 1, 1, parent,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_TOOLBAR)),
                                GetModuleHandleW(nullptr), nullptr);
    if (!g_toolbar) return;
    SendMessageW(g_toolbar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    SendMessageW(g_toolbar, TB_SETBITMAPSIZE, 0, MAKELPARAM(16, 16));
    // Texte bleiben für Tooltips/Barrierefreiheit verfügbar, vergrößern aber
    // die klassischen Icon-Knöpfe nicht zu einer breiten Textleiste.
    SendMessageW(g_toolbar, TB_SETEXTENDEDSTYLE, 0, TBSTYLE_EX_MIXEDBUTTONS);
    TBBUTTON buttons[sizeof(TOOLBAR_ITEMS) / sizeof(TOOLBAR_ITEMS[0])]{};
    int image = 0;
    for (size_t i = 0; i < sizeof(TOOLBAR_ITEMS) / sizeof(TOOLBAR_ITEMS[0]); ++i) {
        const ToolbarItem& item = TOOLBAR_ITEMS[i];
        buttons[i].fsState = TBSTATE_ENABLED;
        buttons[i].idCommand = item.command;
        buttons[i].iString = -1;
        if (item.command) {
            buttons[i].iBitmap = image++;
            // Modus- und Werkzeugknöpfe rasten ein wie die XP-Leisten.
            const bool layer = item.command >= ID_MENU_LAYER_TERRAIN && item.command <= ID_MENU_LAYER_EVENTS;
            const bool tool = item.command == IDC_BTN_PLACE || item.command == IDC_BTN_SELECT ||
                              item.command == IDC_BTN_MOVE || item.command == IDC_BTN_PAINT ||
                              item.command == IDC_BTN_HEIGHT;
            // B2: Die Formgruppe rastet wie die Werkzeuge ein (eigene Gruppe,
            // durch den Trenner von den Werkzeugen getrennt).
            const bool shape = item.command >= IDC_BTN_SHAPE_PEN &&
                               item.command <= IDC_BTN_SHAPE_FILL;
            buttons[i].fsStyle = (layer || tool || shape) ? BTNS_CHECKGROUP : BTNS_BUTTON;
            if (layer && item.command == ID_MENU_LAYER_TERRAIN + static_cast<int>(g.layer))
                buttons[i].fsState |= TBSTATE_CHECKED;
            if (tool && item.command == IDC_BTN_PLACE) buttons[i].fsState |= TBSTATE_CHECKED;
            if (shape && item.command == IDC_BTN_SHAPE_PEN + static_cast<int>(g.brush_shape))
                buttons[i].fsState |= TBSTATE_CHECKED;
        } else {
            buttons[i].iBitmap = main_layout_scale(8, g.main_dpi);
            buttons[i].fsStyle = BTNS_SEP;
        }
    }
    SendMessageW(g_toolbar, TB_ADDBUTTONS,
                 sizeof(buttons) / sizeof(buttons[0]), reinterpret_cast<LPARAM>(buttons));
    for (const ToolbarItem& item : TOOLBAR_ITEMS) {
        if (!item.command) continue;
        TBBUTTONINFOW info{};
        info.cbSize = sizeof(info);
        info.dwMask = TBIF_TEXT;
        info.pszText = const_cast<LPWSTR>(item.tip);
        SendMessageW(g_toolbar, TB_SETBUTTONINFOW, item.command, reinterpret_cast<LPARAM>(&info));
    }
    toolbar_set_dpi(g.main_dpi);
}

void palette_place(MainPanel& panel, int width, int content_height) {
    const MainPaletteLayout p = main_palette_layout(width, content_height, panel.dpi);
    auto put = [&](int id, MainRect rect) {
        if (HWND child = GetDlgItem(panel.window, id)) main_panel_place(panel, child, rect);
    };
    // Etappe 38: IDC_GRP_TOOL/radios/IDC_GRP_ACT/delete/duplicate bleiben als
    // IDs erhalten, haben aber keine Fenster mehr.
    put(IDC_GRP_PREFAB, p.prefabs);
    put(IDC_PREFAB_LIST, p.prefab_list);
    put(IDC_BTN_ROTATE, p.rotate);
}

void inspector_place(MainPanel& panel, int width, int content_height) {
    const MainInspectorLayout p = main_inspector_layout(width, content_height, panel.dpi);
    auto put = [&](int id, MainRect rect) { main_panel_place(panel, GetDlgItem(panel.window, id), rect); };
    put(IDC_LBL_OBJECTS, p.objects_label);
    put(IDC_OBJ_LIST, p.objects);
    put(IDC_LBL_MARKERS, p.markers_label);
    put(IDC_MARKER_LIST, p.markers);
    put(IDC_GRP_PROPS, p.props);
    const int labels[4] = {IDC_LBL_X, IDC_LBL_Z, IDC_LBL_ROT, IDC_LBL_TEX};
    const int fields[4] = {IDC_ED_X, IDC_ED_Z, IDC_ED_ROT, IDC_ED_TEX};
    for (int i = 0; i < 4; ++i) { put(labels[i], p.labels[i]); put(fields[i], p.fields[i]); }
    put(IDC_BTN_APPLY, p.apply);
    put(IDC_LBL_PROPS_HINT, p.hint);
    put(IDC_BTN_INSP_PLACEMENT, p.placement);
    put(IDC_BTN_INSP_EVENTS, p.events);
}

BOOL CALLBACK main_font_child(HWND child, LPARAM param) {
    const HWND parent = GetParent(child);
    if ((parent == g.main && child != g.view && child != g_toolbar &&
         child != g.palette.window && child != g.inspector.window) ||
        parent == g.palette.window || parent == g.inspector.window) {
        SendMessageW(child, WM_SETFONT, static_cast<WPARAM>(param), TRUE);
    }
    return TRUE;
}

void main_set_dpi(unsigned dpi) {
    const unsigned old_dpi = g.main_dpi;
    g.main_dpi = main_layout_dpi(dpi);
    main_panel_set_dpi(g.palette, g.main_dpi);
    main_panel_set_dpi(g.inspector, g.main_dpi);
    if (HFONT font = event_view_make_font(g.main_dpi)) {
        const HFONT old = g.main_font;
        g.main_font = font;
        if (g.main) EnumChildWindows(g.main, main_font_child, reinterpret_cast<LPARAM>(font));
        if (old) DeleteObject(old);
    }
    if (g.list_prefab)
        SendMessageW(g.list_prefab, LB_SETITEMHEIGHT, 0, main_layout_scale(22, g.main_dpi));
    if (g.map_tree) SendMessageW(g.map_tree, TVM_SETITEMHEIGHT, static_cast<WPARAM>(-1), 0);
    if (g.list_objs && old_dpi != g.main_dpi) {
        // Von Nutzern angepasste Spaltenbreiten beim Monitorwechsel bewahren.
        for (int i = 0; i < 7; ++i) {
            const int old_width = ListView_GetColumnWidth(g.list_objs, i);
            ListView_SetColumnWidth(g.list_objs, i,
                std::max(1, event_layout_rescale(old_width, old_dpi, g.main_dpi)));
        }
    }
    toolbar_set_dpi(g.main_dpi);
    map_tree_set_dpi(g.main_dpi);
    object_list_set_dpi(g.main_dpi);
    marker_list_set_dpi(g.main_dpi);
}

void layout_children(bool resize_renderer = true) {
    if (!g.main || !g.view || !g.status || !g.palette.window || !g.inspector.window) return;
    RECT client{};
    GetClientRect(g.main, &client);
    const int width = std::max(0, static_cast<int>(client.right));
    const int height = std::max(0, static_cast<int>(client.bottom));
    SendMessageW(g.status, WM_SIZE, 0, 0);
    RECT status{};
    GetWindowRect(g.status, &status);
    const int status_h = std::max(0, static_cast<int>(status.bottom - status.top));
    const int toolbar_h = toolbar_height();
    const MainRect old_split = g.main_layout.splitter;
    const MainWindowLayout layout = main_window_layout(width, height, toolbar_h, status_h,
                                                       g.wanted_map_height, g.main_dpi,
                                                       g.settings.left_width, g.settings.right_width,
                                                       g.settings.inspector_visible);
    g.main_layout = layout;
    auto move = [](HWND child, MainRect r) {
        if (child) SetWindowPos(child, nullptr, r.x, r.y, r.w, r.h,
                                SWP_NOZORDER | SWP_NOACTIVATE);
    };
    move(g_toolbar, {0, 0, width, toolbar_h});
    if (g.btn_error) {
        // Etappe 38: oben rechts, direkt neben dem Windows-Schließen-Symbol.
        // Das Fenster selbst hat keine Win32-Titelleiste-Zeichenfläche; ein
        // kleines Kindfenster bleibt dort sichtbar und anklickbar.
        const int size = main_layout_scale(20, g.main_dpi);
        SetWindowPos(g.btn_error, HWND_TOP,
                     width - size - main_layout_scale(4, g.main_dpi),
                     main_layout_scale(3, g.main_dpi), size, size,
                     SWP_NOACTIVATE);
    }
    move(g.palette.window, layout.palette);
    move(g.inspector.window, layout.inspector);
    // B1: ausgeblendeter Inspektor ist ganz weg, damit Tabulator und Maus
    // nicht in einer unsichtbaren Spalte landen.
    const bool inspector_shown = IsWindowVisible(g.inspector.window) != FALSE;
    if (inspector_shown != g.settings.inspector_visible)
        ShowWindow(g.inspector.window, g.settings.inspector_visible ? SW_SHOW : SW_HIDE);
    move(GetDlgItem(g.main, IDC_LBL_MAPS), layout.maps_label);
    move(GetDlgItem(g.main, IDC_MAP_NEW_BUTTON), layout.maps_new);
    const HWND map_props = GetDlgItem(g.main, IDC_MAP_PROPS_BUTTON);
    move(map_props, layout.maps_props);
    const bool compact_props = main_map_props_compact(layout.maps_props.w, g.main_dpi);
    if (map_props && compact_props != g.map_props_compact) {
        SetWindowTextW(map_props, compact_props ? L"F2" : L"Eigenschaften");
        g.map_props_compact = compact_props;
    }
    move(g.map_tree, layout.maps_tree);
    move(g.view, layout.viewport);
    main_panel_update(g.palette);
    main_panel_update(g.inspector);

    // Das erste Feld enthält Bedienhinweise und Warnungen; die restlichen
    // Felder zeigen Objektzahl, Cursor und Raster/FPS.
    const int parts[4] = {width * 40 / 100, width * 52 / 100, width * 77 / 100, -1};
    SendMessageW(g.status, SB_SETPARTS, 4, reinterpret_cast<LPARAM>(parts));
    // Auch die frühere Leistenposition löschen, damit beim Ziehen keine
    // verbliebenen Linien auf dem Hauptfenster-Hintergrund stehen bleiben.
    RECT previous{old_split.x, old_split.y, old_split.x + old_split.w, old_split.y + old_split.h};
    RECT splitter{layout.splitter.x, layout.splitter.y,
                  layout.splitter.x + layout.splitter.w, layout.splitter.y + layout.splitter.h};
    InvalidateRect(g.main, &previous, TRUE);
    InvalidateRect(g.main, &splitter, TRUE);
    update_error_indicator();

    if (resize_renderer) {
        // Der Viewport hat WS_EX_CLIENTEDGE: die Swapchain muss zum inneren
        // Client-Rechteck passen, nicht zur äußeren Fenstergröße.
        RECT view{};
        GetClientRect(g.view, &view);
        renderer_resize(static_cast<int>(view.right - view.left),
                        static_cast<int>(view.bottom - view.top));
    }
}

void update_title() {
    std::wstring title = L"RuneEditor";
    if (!g.project_name.empty()) title += L" — " + utf8_to_wide(g.project_name);
    if (g.cur_map >= 0) {
        title += L" — " + (g.cur_map < static_cast<int>(g.map_names.size())
                               ? utf8_to_wide(g.map_names[g.cur_map]) : L"?");
        if (g.dirty) title += L" *";
    }
    SetWindowTextW(g.main, title.c_str());
}

void status_text(int part, const std::wstring& text) {
    SendMessageW(g.status, SB_SETTEXTW, part, reinterpret_cast<LPARAM>(text.c_str()));
}

// Etappe 38: kleiner Fehlerindicator oben rechts. Er zeigt die vorhandene
// Problemliste (F10) und Geländefehler; ein Klick öffnet den bekannten Dialog.
void update_error_indicator() {
    if (!g.btn_error) return;
    const bool has_error = !g_issues.empty() || g.terrain_memory_error ||
                           !g.terrain_error.empty();
    ShowWindow(g.btn_error, has_error ? SW_SHOW : SW_HIDE);
    if (has_error) SetWindowTextW(g.btn_error, L"!");
}

void update_status() {
    wchar_t buf[128];
    // Andere Aktionen überschreiben status_mode. Ein ausgefallenes Terrain
    // muss trotzdem sichtbar bleiben, bis ein Neuaufbau wieder gelingt.
    if (g.terrain_memory_error || !g.terrain_error.empty()) status_text(0, L"Keine Gelände-Vorschau — F10");
    else if (!g.terrain_warning.empty()) status_text(0, L"Boden-Vorschau eingeschränkt — F10");
    else if (g.terrain_field_warning || g.atmosphere_warning) status_text(0, L"Terrain-/Atmosphäre-Ersatz — F10");
    else status_text(0, g.status_mode);
    std::swprintf(buf, 128, L"Objekte: %d", g.objects ? static_cast<int>(g.objects->arr.size()) : 0);
    status_text(1, buf);
    if (g.hover_valid) {
        // Etappe 19c: im Setzen-Modus zeigt das Feld, WO der Geist einrastet
        // und wie er gedreht ist - genau das setzt der Klick.
        if (g.place_mode) {
            const float grid = active_grid();
            const float gx = grid > 0.0f ? std::round(g.hover_pos.x / grid) * grid : g.hover_pos.x;
            const float gz = grid > 0.0f ? std::round(g.hover_pos.z / grid) * grid : g.hover_pos.z;
            std::swprintf(buf, 128, L"Setzen @ %.1f / %.1f | Drehung %.0f° (R)",
                          gx, gz, g.place_rot * 180.0f / 3.14159265f);
        } else {
            std::swprintf(buf, 128, L"Cursor: %.1f / %.1f", g.hover_pos.x, g.hover_pos.z);
        }
    } else {
        std::swprintf(buf, 128, L"Cursor: —");
    }
    status_text(2, buf);
    if (g.grid_off) std::swprintf(buf, 128, L"Raster aus | %.0f FPS", g.fps);
    else std::swprintf(buf, 128, L"Raster %.2f m | %.0f FPS", g.grid, g.fps);
    status_text(3, buf);
    update_error_indicator();
}

// ------------------------------------------------------------
//  Viewport: Eingabe (Maus) + D3D-Ausgabe
// ------------------------------------------------------------
// ----------------------------------------------------------------------------
//  Etappe 34: Pinselstriche (Boden/Höhe) und Marker-Ziehen
// ----------------------------------------------------------------------------
bool placement_dialog_open();

// Ein Stempel des laufenden Strichs (bestehende, geprüfte Bearbeitungswege).
bool brush_stamp(float x, float z) {
    const bool snap = !g.grid_off;
    const bool changed = g.stroke_height
        ? height_edit(x, z, g.stroke_shift, snap) > 0
        : splat_edit(x, z, g.paint_size, g.paint_size, g.paint_tex, g.stroke_shift, snap);
    if (changed) { g.stroke_changed = true; g.stroke_regen_pending = true; }
    return changed;
}

// Gelände während des Strichs gedrosselt neu aufbauen (Neuaufbau ist teuer).
void brush_regen_if_due(bool force) {
    if (!g.stroke_regen_pending) return;
    const unsigned long long now = GetTickCount64();
    if (!force && !brush_regen_due(now, g.stroke_last_regen)) return;
    regen_terrain();
    if (!g.stroke_height && g_ts.win) ts_fill_splats();
    g.stroke_last_regen = now;
    g.stroke_regen_pending = false;
}

void begin_brush_stroke(HWND view, const math::Vec3& hit, bool height, bool shift) {
    finish_brush_stroke();
    g.stroke_before = json_write(g.map_root);   // EIN Undo-Schritt pro Strich
    g.stroke_active = true;
    g.stroke_changed = false;
    g.stroke_regen_pending = false;
    g.stroke_height = height;
    g.stroke_shift = shift;
    g.stroke_last_x = hit.x;
    g.stroke_last_z = hit.z;
    g.stroke_last_regen = 0;
    // B2: Rechteck/Ellipse werden erst beim Loslassen gefüllt. Bis dahin
    // zeigt der Viewport nur den Umriss - ein Undo-Schritt für die ganze Form.
    if (brush_shape_is_area(g.brush_shape)) {
        g.stroke_anchor_x = hit.x;
        g.stroke_anchor_z = hit.z;
        const std::wstring form = utf8_to_wide(brush_shape_name(g.brush_shape));
        status_mode((form + L" aufziehen … (Maus gedrückt halten)").c_str());
        SetCapture(view);
        if (GetCapture() != view) finish_brush_stroke();
        return;
    }
    if (brush_shape_is_fill(g.brush_shape)) {
        // Kein Stempel hier: erst beim Loslassen EINE Fläche über die Karte.
        status_mode(L"Füllen: Loslassen legt eine Bodenschicht über die ganze Karte");
        SetCapture(view);
        if (GetCapture() != view) finish_brush_stroke();
        return;
    }
    const bool changed = brush_stamp(hit.x, hit.z);
    brush_regen_if_due(true);
    if (!g.stroke_active) return;               // Budget-Meldung hat abgebrochen
    status_mode(changed ? (height ? (shift ? L"Senke malen … (Maus gedrückt halten)"
                                           : L"Höhe malen … (Maus gedrückt halten)")
                                  : (shift ? L"Radieren … (Maus gedrückt halten)"
                                           : L"Boden malen … (Maus gedrückt halten)"))
                        : L"Kein Terrain hier");
    SetCapture(view);
    if (GetCapture() != view) finish_brush_stroke();
}

void continue_brush_stroke(const math::Vec3& hit) {
    if (!g.stroke_active) return;
    // B2: Bei Flächen nur die zweite Ecke nachziehen (Vorschau), nicht stempeln.
    if (brush_shape_is_area(g.brush_shape)) {
        g.stroke_last_x = hit.x;
        g.stroke_last_z = hit.z;
        return;
    }
    const float stamp_grid = g.grid_off ? 0.01f : g.grid;
    const float spacing = brush_stroke_spacing(g.paint_size, stamp_grid);
    if (!brush_stroke_should_stamp({g.stroke_last_x, g.stroke_last_z}, {hit.x, hit.z}, spacing, stamp_grid)) return;
    g.stroke_last_x = hit.x;
    g.stroke_last_z = hit.z;
    brush_stamp(hit.x, hit.z);
    brush_regen_if_due(false);
}

void finish_brush_stroke() {
    if (!g.stroke_active) return;
    g.stroke_active = false;                    // zuerst: ReleaseCapture ruft uns erneut
    // XP-Füllwerkzeug in 3D: eine einzige Bodenschicht über die gesamte Karte
    // statt vieler kleiner Stempel. splat_edit prüft dasselbe Terrain-Budget
    // und schreibt in dieselbe terrain.splats-Liste wie der Pinsel.
    if (brush_shape_is_fill(g.brush_shape)) {
        if (!g.stroke_height && g.terrain && g.terrain->ready()) {
            const float breite = g.terrain->width();
            const float hoehe = g.terrain->height();
            if (breite > 0.0f && hoehe > 0.0f &&
                splat_edit(0.0f, 0.0f, breite, hoehe, g.paint_tex, false, false)) {
                g.stroke_changed = true;
                g.stroke_regen_pending = true;
            }
        } else {
            status_mode(L"Füllen wirkt nur im Boden-Modus");
        }
    }
    // B2: Fläche in einem Zug füllen. Die Stempelzahl ist begrenzt, und ein
    // Budget-Abbruch von splat_edit beendet die Schleife sofort.
    if (brush_shape_is_area(g.brush_shape)) {
        auto zellen = brush_shape_stamps(g.brush_shape,
            {g.stroke_anchor_x, g.stroke_anchor_z}, {g.stroke_last_x, g.stroke_last_z},
            g.paint_size, g.grid);
        // Budget EINMAL vorab prüfen (dieselbe Engine-Funktion wie splat_edit).
        // Sonst würde eine zu große Form für jede Zelle eine Meldung öffnen.
        if (!g.stroke_height && !g.stroke_shift && !zellen.empty()) {
            TerrainPreview probe = terrain_preview_read(g.map_root);
            if (probe.ok()) {
                const float s = std::max(g.grid, brush_snap(g.paint_size, g.grid));
                for (const BrushPoint& p : zellen)
                    probe.splats.push_back(world::SplatRect{p.x - s * 0.5f, p.z - s * 0.5f,
                                                            s, s, g.paint_tex});
                if (world::terrain_check_splats(probe.plan, probe.splats) !=
                    world::TerrainProblem::None) {
                    MessageBoxW(g.main,
                                L"Diese Form würde das Terrain-Budget überschreiten. "
                                L"Kleiner ziehen oder den Pinsel vergrößern.",
                                L"Terrain", MB_OK | MB_ICONWARNING);
                    zellen.clear();
                }
            }
        }
        int fehlversuche = 0;
        for (const BrushPoint& zelle : zellen) {
            if (brush_stamp(zelle.x, zelle.z)) { fehlversuche = 0; continue; }
            // Einzelne Randzellen können außerhalb des Terrain liegen; dauert
            // der Ausfall an, ist etwas grundsätzlich unmöglich - abbrechen.
            if (++fehlversuche >= 3) break;
        }
    }
    brush_regen_if_due(true);
    if (g.stroke_changed) {
        push_undo_text(g.height_mode ? "Höhe gemalt" : "Boden gemalt", std::move(g.stroke_before));
        g.dirty = true;
        update_title();
        if (brush_shape_is_fill(g.brush_shape)) {
            status_mode(L"Bodenfläche gefüllt (Strg+Z nimmt es zurück)");
        } else if (brush_shape_is_area(g.brush_shape)) {
            const std::wstring form = utf8_to_wide(brush_shape_name(g.brush_shape));
            status_mode((form + L" gefüllt (Strg+Z nimmt es zurück)").c_str());
        } else {
            status_mode(g.stroke_height ? L"Höhenstrich fertig (Strg+Z nimmt ihn zurück)"
                                        : L"Bodenstrich fertig (Strg+Z nimmt ihn zurück)");
        }
    }
    g.stroke_before.clear();
    g.stroke_changed = false;
    if (GetCapture() == g.view) ReleaseCapture();
}

// Event/NPC ziehen (XP: Event per Ziehen verschieben). Gesperrt, solange
// F6/F5 offene Arbeitsstände halten, damit deren Formulare nicht veralten.
bool begin_marker_drag(HWND view, const MapMarker& marker, const EditorViewRay& ray) {
    finish_marker_drag();
    if (event_editor_open() || placement_dialog_open() || g.props_dlg) return false;
    const float plane_y = base_y_at(static_cast<float>(marker.x), static_cast<float>(marker.z)) +
                          static_cast<float>(marker.y);
    if (!std::isfinite(plane_y) || std::fabs(ray.direction.y) <= 1e-4f) return false;
    const float t = (plane_y - ray.origin.y) / ray.direction.y;
    if (!std::isfinite(t) || t <= 0.0f) return false;
    const math::Vec3 anchor = math::add(ray.origin, math::scale(ray.direction, t));
    g.marker_dragging = true;
    g.marker_drag_undo = false;
    g.marker_drag_kind = static_cast<int>(marker.kind);
    g.marker_drag_index = marker.index;
    g.marker_start_x = marker.x;
    g.marker_start_z = marker.z;
    g.marker_anchor_x = anchor.x;
    g.marker_anchor_z = anchor.z;
    g.drag_y = plane_y;
    SetCapture(view);
    if (GetCapture() != view) { finish_marker_drag(); return false; }
    return true;
}

void continue_marker_drag(const EditorViewRay& ray) {
    if (!g.marker_dragging || std::fabs(ray.direction.y) <= 1e-4f) return;
    const float t = (g.drag_y - ray.origin.y) / ray.direction.y;
    if (!std::isfinite(t) || t <= 0.0f) return;
    const math::Vec3 hit = math::add(ray.origin, math::scale(ray.direction, t));
    const double x = brush_drag_axis(g.marker_start_x, static_cast<double>(hit.x) - g.marker_anchor_x, active_grid());
    const double z = brush_drag_axis(g.marker_start_z, static_cast<double>(hit.z) - g.marker_anchor_z, active_grid());
    const auto kind = static_cast<MapMarkerKind>(g.marker_drag_kind);
    MapMarker current;
    if (!map_marker_read(g.map_root, kind, g.marker_drag_index, current) ||
        (current.x == x && current.z == z)) return;
    if (!g.marker_drag_undo) { push_undo("Event/NPC verschoben"); g.marker_drag_undo = true; }
    if (map_marker_move(g.map_root, kind, g.marker_drag_index, x, z)) {
        g.dirty = true;
        update_title();
        wchar_t buf[128];
        swprintf(buf, 128, L"%ls verschieben: %.2f / %.2f", kind == MapMarkerKind::Npc ? L"NPC" : L"Event", x, z);
        status_mode(buf);
    }
}

void finish_marker_drag() {
    if (!g.marker_dragging) return;
    g.marker_dragging = false;
    // Auswahl neu fassen: Der Schnappschuss enthält die neue Position, sonst
    // würde der anschließende Doppelklick das Ziel nicht mehr erkennen.
    const auto kind = static_cast<MapMarkerKind>(g.marker_drag_kind);
    g.marker_selection = map_marker_select(g.map_root, kind, g.marker_drag_index, g.map_epoch);
    if (g.marker_drag_undo) status_mode(L"Verschoben (Strg+Z nimmt es zurück) — Doppelklick öffnet");
    g.marker_drag_undo = false;
    if (GetCapture() == g.view) ReleaseCapture();
}

LRESULT CALLBACK view_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    // Bereits gepostete Mausaktionen können eine MessageBox-Schleife noch
    // erreichen. Keine JSON-Bearbeitung während einer Datenentscheidung;
    // Mouse-Up bleibt für Capture-/Drag-Aufräumen zulässig.
    if (g.data_prompt_active &&
        ((msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST && msg != WM_LBUTTONUP && msg != WM_RBUTTONUP) ||
         msg == WM_CONTEXTMENU)) return 0;
    // Während eines offenen Dialogs keine Kamera-/Editier-Eingaben.
    if (g.props_dlg && (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST)) return 0;
    switch (msg) {
        case WM_SIZE:
            return 0;
        case WM_RBUTTONDOWN:
        case WM_RBUTTONDBLCLK:
            cancel_object_drag();
            g.look_drag = true;
            g.look_moved = false;
            g.right_down = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            g.last_mouse = g.right_down;
            SetCapture(h);
            if (GetCapture() != h) g.look_drag = false;
            return 0;
        case WM_RBUTTONUP: {
            const int dx = GET_X_LPARAM(lp) - g.right_down.x;
            const int dy = GET_Y_LPARAM(lp) - g.right_down.y;
            const bool click = g.look_drag && !g.look_moved &&
                std::abs(dx) < std::max(2, GetSystemMetrics(SM_CXDRAG)) &&
                std::abs(dy) < std::max(2, GetSystemMetrics(SM_CYDRAG));
            g.look_drag = false;
            if (GetCapture() == h) ReleaseCapture();
            if (click) {
                POINT screen{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                ClientToScreen(h, &screen);
                show_view_context(h, screen);
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            const int mx = GET_X_LPARAM(lp);
            const int my = GET_Y_LPARAM(lp);
            if (g.look_drag) {
                if (std::abs(mx - g.right_down.x) >= std::max(2, GetSystemMetrics(SM_CXDRAG)) ||
                    std::abs(my - g.right_down.y) >= std::max(2, GetSystemMetrics(SM_CYDRAG))) g.look_moved = true;
                if (g.look_moved) {
                    if (g.cam_top_down) {
                        // In der Draufsicht schiebt die rechte Maustaste die
                        // Karte (Pan), statt die senkrechte Kamerabasis zu kippen.
                        RECT view_rect{};
                        GetClientRect(h, &view_rect);
                        const float pixels = static_cast<float>(std::max(1, static_cast<int>(view_rect.bottom)));
                        const float meters_per_pixel = editor_ortho_height(g.cam_ortho_height) / pixels;
                        g.cam_pos.x -= static_cast<float>(mx - g.last_mouse.x) * meters_per_pixel;
                        g.cam_pos.z += static_cast<float>(my - g.last_mouse.y) * meters_per_pixel;
                    } else {
                        g.cam_yaw   += static_cast<float>(mx - g.last_mouse.x) * 0.005f;
                        g.cam_pitch -= static_cast<float>(my - g.last_mouse.y) * 0.005f;
                        g.cam_pitch = std::clamp(g.cam_pitch, -1.45f, 1.45f);
                    }
                }
            }
            g.last_mouse.x = mx;
            g.last_mouse.y = my;
            g.mouse_x = static_cast<float>(mx);
            g.mouse_y = static_cast<float>(my);
            // XP-Auswahlwerkzeug: Rechteck aufziehen; loslassen wählt alle
            // Objekte und Marker im Bereich aus.
            if (g.area_selecting) {
                if (!(wp & MK_LBUTTON)) { finish_area_selection(); return 0; }
                math::Vec3 hit{};
                const EditorViewRay ray = view_ray(h, mx, my);
                if (terrain_hit(ray.origin, ray.direction, hit)) {
                    g.area_current_x = hit.x;
                    g.area_current_z = hit.z;
                }
                return 0;
            }
            // Etappe 34: laufender Pinselstrich bzw. Marker-Ziehen.
            if (g.stroke_active) {
                if (!(wp & MK_LBUTTON)) { finish_brush_stroke(); return 0; }
                math::Vec3 hit{};
                const EditorViewRay ray = view_ray(h, mx, my);
                if (terrain_hit(ray.origin, ray.direction, hit)) continue_brush_stroke(hit);
                return 0;
            }
            if (g.marker_dragging) {
                if (!(wp & MK_LBUTTON)) { finish_marker_drag(); return 0; }
                continue_marker_drag(view_ray(h, mx, my));
                return 0;
            }
            if (g.dragging && g.objects && g.obj_drag >= 0 && g.sel_obj == g.obj_drag &&
                g.obj_drag < static_cast<int>(g.objects->arr.size())) {
                // Ein künstliches WM_MOUSEMOVE an der Klickposition darf das
                // Objekt noch nicht verschieben (auch nicht ans Raster).
                if (!g.drag_pointer_moved && mx == g.drag_mouse_x && my == g.drag_mouse_y) return 0;
                g.drag_pointer_moved = true;
                // Ray-Schnitt auf der ursprünglichen horizontalen Ebene. Der
                // Versatz zum Griffpunkt verhindert ein Springen beim Klick.
                // Orthografie nutzt hier ebenfalls den pixelgenauen Ursprung.
                const EditorViewRay ray = view_ray(h, mx, my);
                const math::Vec3& dir = ray.direction;
                if (std::fabs(dir.y) > 1e-4f) {
                    const float t = (g.drag_y - ray.origin.y) / dir.y;
                    if (t > 0.0f && std::isfinite(t)) {
                        const math::Vec3 hit = math::add(ray.origin, math::scale(dir, t));
                        JsonValue& object = g.objects->arr[static_cast<size_t>(g.obj_drag)];
                        ObjectDragEdit edit = object_drag_prepare(object, g.drag_original,
                            static_cast<double>(hit.x) - g.drag_anchor_x,
                            static_cast<double>(hit.z) - g.drag_anchor_z, g.drag_grid);
                        if (edit.ok && edit.changed) {
                            if (!g.drag_undo_pushed) { push_undo("Objekt verschoben"); g.drag_undo_pushed = true; }
                            object = std::move(edit.value);
                            g.dirty = true;
                            sync_property_fields();
                            sync_object_list();
                            update_title();
                        }
                    }
                }
            }
            return 0;
        }
        case WM_CONTEXTMENU: {
            // Tastatur-Kontextmenü (Shift+F10); Mausklick wird in WM_RBUTTONUP
            // explizit erzeugt, um ihn von einem Kamera-Drag zu unterscheiden.
            POINT pt{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            if (pt.x == -1 && pt.y == -1) {
                pt = {static_cast<LONG>(g.mouse_x), static_cast<LONG>(g.mouse_y)};
                ClientToScreen(h, &pt);
            }
            show_view_context(h, pt);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            cancel_object_drag();
            const float delta = static_cast<short>(GET_WHEEL_DELTA_WPARAM(wp)) / 120.0f;
            if (g.cam_top_down) {
                // Orthografie zoomt über die sichtbare Spannweite, nicht durch
                // Dolly: Ein reines Vor/Zurück würde dort nichts vergrößern.
                g.cam_ortho_height = editor_ortho_zoom(g.cam_ortho_height, delta);
            } else if (wp & MK_SHIFT) {
                g.cam_pos.y += delta * 2.0f;
            } else {
                // Perspektive: Dolly entlang der Blickrichtung (Etappe 17h).
                const math::Vec3 fwd = cam_forward();
                g.cam_pos.x += fwd.x * delta * 4.0f;
                g.cam_pos.y += fwd.y * delta * 4.0f;
                g.cam_pos.z += fwd.z * delta * 4.0f;
                g.cam_pos.y = std::max(1.5f, g.cam_pos.y);   // nicht unter den Boden
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            // Nach einem Viewport-Klick landen Tastatureingaben nicht weiter
            // im zuvor aktiven Eigenschaftenfeld.
            SetFocus(h);
            // Strahl aus Kamera und Pixel (Koordinaten direkt vom Ereignis).
            const EditorViewRay ray = view_ray(h, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            const math::Vec3& dir = ray.direction;
            MapMarker marker;
            if (view_marker_hit(ray, marker)) {
                if (g.sel_obj >= 0 && !select_object(-1)) return 0;
                g.marker_selection = map_marker_select(g.map_root, marker.kind, marker.index, g.map_epoch);
                // Etappe 34 (XP): im Modus Events und mit „Verschieben“ per Ziehen bewegen.
                const bool can_drag = g.layer == EditorLayer::Events || g.move_mode;
                if (can_drag && begin_marker_drag(h, marker, ray)) {
                    status_mode(marker.kind == MapMarkerKind::Npc
                        ? L"NPC: ziehen = verschieben, Doppelklick = bearbeiten"
                        : L"Event: ziehen = verschieben, Doppelklick = Event-Editor");
                } else if (can_drag && (event_editor_open() || placement_dialog_open())) {
                    status_mode(L"Ausgewählt — zum Verschieben erst Event-Editor/F5 schließen");
                } else {
                    status_mode(marker.kind == MapMarkerKind::Npc
                        ? L"NPC ausgewählt — Doppelklick öffnet die Bearbeitung"
                        : L"Event ausgewählt — Doppelklick öffnet den Event-Editor");
                }
                return 0;
            }
            g.marker_selection = {};
            // Etappe 33 (XP-Ereignisebene): Im Modus Events setzt/malt ein
            // Klick daneben nichts; er hebt nur die Auswahl auf.
            if (g.layer == EditorLayer::Events) {
                if (g.sel_obj >= 0 && !select_object(-1)) return 0;
                status_mode(L"Modus Events: Event/NPC anklicken, Doppelklick öffnet | "
                            L"Doppelklick auf freien Boden = neues Event");
                return 0;
            }

            if (g.height_mode) {
                // Etappe 18l: Berge malen - Linksklick = Hügel anheben,
                // Shift+Klick = Senke abtragen. Jeder Klick ist ein weicher
                // Pinsel (cos-Falloff) im Karten-JSON ("terrain.heights"),
                // Mehrfachklicken stapelt die Höhe.
                // Etappe 34: Höhe als Pinselstrich (Maus gedrückt halten),
                // Shift = Senke. Ein Undo-Schritt für den ganzen Strich.
                math::Vec3 hit{};
                if (terrain_hit(ray.origin, dir, hit))
                    begin_brush_stroke(h, hit, true, (wp & MK_SHIFT) != 0);
                else status_mode(L"Kein Terrain hier");
            } else if (g.paint_mode) {
                // Etappe 34: Boden als Pinselstrich, Shift = Radierer.
                math::Vec3 hit{};
                if (terrain_hit(ray.origin, dir, hit))
                    begin_brush_stroke(h, hit, false, (wp & MK_SHIFT) != 0);
                else status_mode(L"Kein Terrain hier");
            } else if (g.place_mode) {
                math::Vec3 hit{};
                if (terrain_hit(ray.origin, dir, hit)) {
                    place_object(hit.x, hit.z);   // push_undo() steckt in place_object
                    update_title();
                }
            } else {
                float t = 0.0f;
                const int idx = object_hit(ray.origin, dir, t);
                if (!select_object(idx)) return 0;
                status_mode(idx >= 0 ? L"Ausgewählt" : L"Kein Treffer");
                if (idx < 0 && selection_mode()) {
                    // Freier Boden im Auswahlwerkzeug: Bereich aufspannen.
                    math::Vec3 hit{};
                    if (!terrain_hit(ray.origin, dir, hit)) return 0;
                    g.area_selecting = true;
                    g.area_anchor_x = g.area_current_x = hit.x;
                    g.area_anchor_z = g.area_current_z = hit.z;
                    g.area_selection = {};
                    SetCapture(h);
                    if (GetCapture() != h) { g.area_selecting = false; return 0; }
                    status_mode(L"Bereich aufziehen … (Loslassen wählt Objekte und Events)");
                    return 0;
                }
                if (g.move_mode && idx >= 0) {
                    // Auch bei erneutem Klick auf dasselbe Objekt dürfen nicht
                    // übernommene Felder beim ersten Drag-Schritt nicht verschwinden.
                    if (!resolve_object_edits() || !object_viewable(idx)) return 0;
                    const float drag_y = base_y_at(obj_number(idx, "x", 0), obj_number(idx, "z", 0)) +
                                         obj_number(idx, "y", 0);
                    if (!std::isfinite(drag_y) || std::fabs(dir.y) <= 1e-4f) return 0;
                    const float t_plane = (drag_y - ray.origin.y) / dir.y;
                    if (!std::isfinite(t_plane) || t_plane <= 0.0f) return 0;
                    const math::Vec3 anchor = math::add(ray.origin, math::scale(dir, t_plane));
                    if (!std::isfinite(anchor.x) || !std::isfinite(anchor.z)) return 0;
                    // Capture sofort; Undo erst beim ersten Positionswechsel.
                    g.obj_drag = idx;
                    g.drag_undo_pushed = false;
                    g.drag_pointer_moved = false;
                    g.drag_mouse_x = GET_X_LPARAM(lp);
                    g.drag_mouse_y = GET_Y_LPARAM(lp);
                    g.drag_y = drag_y;
                    g.drag_anchor_x = anchor.x;
                    g.drag_anchor_z = anchor.z;
                    g.drag_grid = active_grid();
                    g.drag_original = g.objects->arr[static_cast<size_t>(idx)];
                    g.dragging = true;
                    SetCapture(h);
                    if (GetCapture() != h) { cancel_object_drag(); return 0; }
                    status_mode(L"Ziehen ...");
                }
            }
            return 0;
        }
        case WM_LBUTTONDBLCLK: {
            SetFocus(h);
            MapMarker marker;
            if (view_marker_hit(view_ray(h, GET_X_LPARAM(lp), GET_Y_LPARAM(lp)), marker)) {
                if (map_marker_same(g.marker_selection, g.map_root, marker.kind, marker.index, g.map_epoch)) {
                    cancel_object_drag();
                    if (marker.kind == MapMarkerKind::Event) open_event_at(static_cast<int>(marker.index));
                    else {
                        // Der Platzierdialog arbeitet auf einer Kartenkopie;
                        // F6 muss vorher seine offenen Eingaben klären.
                        if (!resolve_event_editor() ||
                            !map_marker_same(g.marker_selection, g.map_root, marker.kind, marker.index, g.map_epoch)) return 0;
                        close_event_editor();
                        open_placement_dialog(static_cast<int>(marker.index));
                    }
                } else {
                    g.marker_selection = map_marker_select(g.map_root, marker.kind, marker.index, g.map_epoch);
                    status_mode(L"Anderes Ziel ausgewählt — erneut doppelklicken zum Öffnen");
                }
                return 0;
            }
            // Zwei schnelle Pinsel-/Setzklicks auf freien Boden bleiben zwei
            // Aktionen. Ein abgerutschter zweiter Event-Klick setzt nichts.
            if (g.marker_selection.kind != MapMarkerKind::None) { g.marker_selection = {}; return 0; }
            // Etappe 33 (XP): Ereignisebene + Doppelklick auf freien Boden =
            // neues Event an dieser Stelle. Nutzt den bestehenden F6-Weg
            // (ev_new_event: Raster, freie ID, Undo, Namensprüfung).
            if (editor_empty_double_click(g.layer) == EditorEmptyDoubleClick::NewEvent) {
                math::Vec3 hit{};
                const EditorViewRay ray = view_ray(h, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
                if (!terrain_hit(ray.origin, ray.direction, hit)) {
                    status_mode(L"Kein Boden getroffen — Event bitte auf die Karte setzen");
                    return 0;
                }
                cancel_object_drag();
                if (!event_editor_open()) open_event_editor();
                if (!event_editor_open()) return 0;   // Dialog verweigert (z. B. offene Rückfrage)
                g.hover_pos = hit;
                g.hover_valid = true;
                ev_new_event();
                status_mode(L"Neues Event angelegt — im Event-Editor bearbeiten");
                return 0;
            }
            return SendMessageW(h, WM_LBUTTONDOWN, wp, lp);
        }
        case WM_LBUTTONUP:
            // XP-Auswahl Bereich abschließen.
            if (g.area_selecting) { finish_area_selection(); return 0; }
            // Etappe 34: Strich/Marker-Ziehen abschließen (je ein Undo-Schritt).
            if (g.stroke_active) { finish_brush_stroke(); return 0; }
            if (g.marker_dragging) { finish_marker_drag(); return 0; }
            if (g.dragging) {
                const bool moved = g.drag_undo_pushed;
                if (g.obj_drag >= 0 && g.objects) {
                    core::log_info("Drag-Ende: idx=" + std::to_string(g.obj_drag) +
                                   " x=" + std::to_string(obj_number(g.obj_drag, "x", 0)) +
                                   " z=" + std::to_string(obj_number(g.obj_drag, "z", 0)));
                }
                cancel_object_drag();
                status_mode(moved ? L"Verschoben" : L"Ausgewählt");
            }
            return 0;
        case WM_CAPTURECHANGED:
            if (g.area_selecting) finish_area_selection();
            if (g.dragging || g.stroke_active || g.marker_dragging) cancel_object_drag();
            g.look_drag = false;
            return 0;
        case WM_SETCURSOR:
            // Etappe 34: Mauszeiger zeigt das Werkzeug (Fadenkreuz beim Malen,
            // Kreuzpfeil beim Verschieben), statt immer nur den Pfeil.
            if (LOWORD(lp) == HTCLIENT) {
                const wchar_t* cursor = IDC_ARROW;
                if (g.paint_mode || g.height_mode || g.stroke_active) cursor = IDC_CROSS;
                else if (g.move_mode || g.dragging || g.marker_dragging) cursor = IDC_SIZEALL;
                SetCursor(LoadCursorW(nullptr, cursor));
                return TRUE;
            }
            break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// ------------------------------------------------------------
//  Rendering: Objekte + Auswahl-Rahmen + Platzier-Geist
// ------------------------------------------------------------
void push_object(int i) {
    if (!object_viewable(i)) return;
    const Prefab* pre = prefab_of(obj_type(i));
    if (!pre) return;
    const float x = obj_number(i, "x", 0);
    const float z = obj_number(i, "z", 0);
    const float rot = obj_number(i, "rot", 0);
    const float by = base_y_at(x, z) + obj_number(i, "y", 0);
    const float cd = std::cos(rot), sd = std::sin(rot);
    // Etappe 17f: optionales Objekt-Material ("tex") überschreibt alle Teile.
    int override_tex = -1;
    if (g.objects && i >= 0 && i < static_cast<int>(g.objects->arr.size())) {
        if (const JsonValue* t = g.objects->arr[i].find("tex")) {
            if (t->is_str() && !t->str.empty()) {
                override_tex = g.renderer->texture_index(t->str);
            }
        }
    }
    for (const PrefabPart& part : pre->parts) {
        const float dx = part.d.x, dz = part.d.z;
        const math::Vec3 pos{ x + dx * cd + dz * sd,
                              by + part.d.y,
                              z - dx * sd + dz * cd };
        g.renderer->push_box(pos, part.s, math::Vec3{ 0, rot, 0 }, part.c,
                             override_tex >= 0 ? override_tex : g.renderer->texture_index(part.tex),
                             part.tile);
    }
}

// Gelber Rahmen um das ausgewählte Objekt (12 dünne Kästen).
void push_selection_frame(int i) {
    if (!object_viewable(i)) return;
    const Prefab* pre = prefab_of(obj_type(i));
    if (!pre) return;
    const float x = obj_number(i, "x", 0);
    const float z = obj_number(i, "z", 0);
    const float rot = obj_number(i, "rot", 0);
    const float by = base_y_at(x, z) + obj_number(i, "y", 0);
    const float cd = std::cos(rot), sd = std::sin(rot);

    math::Vec3 mn{ 1e9f, 1e9f, 1e9f }, mx{ -1e9f, -1e9f, -1e9f };
    for (const PrefabPart& part : pre->parts) {
        const float dx = part.d.x, dz = part.d.z;
        const math::Vec3 c{ x + dx * cd + dz * sd, by + part.d.y, z - dx * sd + dz * cd };
        const float hx =  std::fabs(cd) * part.s.x * 0.5f + std::fabs(sd) * part.s.z * 0.5f;
        const float hz =  std::fabs(sd) * part.s.x * 0.5f + std::fabs(cd) * part.s.z * 0.5f;
        const float hy = part.s.y * 0.5f;
        mn.x = std::min(mn.x, c.x - hx); mx.x = std::max(mx.x, c.x + hx);
        mn.y = std::min(mn.y, c.y - hy); mx.y = std::max(mx.y, c.y + hy);
        mn.z = std::min(mn.z, c.z - hz); mx.z = std::max(mx.z, c.z + hz);
    }
    mn = math::sub(mn, math::Vec3{ 0.12f, 0.12f, 0.12f });
    mx = math::add(mx, math::Vec3{ 0.12f, 0.12f, 0.12f });
    const math::Vec3 size = math::sub(mx, mn);
    const math::Vec3 mid = math::scale(math::add(mn, mx), 0.5f);
    const uint32_t col = 0xFFC83C;
    const float th = 0.09f;

    // 4 Kanten unten, 4 oben, 4 vertikal
    const float ys[2] = { mn.y, mx.y };
    for (float y : ys) {
        g.renderer->push_box(math::Vec3{ mid.x, y, mn.z }, math::Vec3{ size.x, th, th },
                             math::Vec3{}, col);
        g.renderer->push_box(math::Vec3{ mid.x, y, mx.z }, math::Vec3{ size.x, th, th },
                             math::Vec3{}, col);
        g.renderer->push_box(math::Vec3{ mn.x, y, mid.z }, math::Vec3{ th, th, size.z },
                             math::Vec3{}, col);
        g.renderer->push_box(math::Vec3{ mx.x, y, mid.z }, math::Vec3{ th, th, size.z },
                             math::Vec3{}, col);
    }
    for (float xv : { mn.x, mx.x }) {
        for (float zv : { mn.z, mx.z }) {
            g.renderer->push_box(math::Vec3{ xv, mid.y, zv }, math::Vec3{ th, size.y, th },
                                 math::Vec3{}, col);
        }
    }
}

// Etappe 19c: Platzier-Vorschau ("Geist"). Der Renderer kennt kein Alpha,
// deshalb wird der Geist eingefärbt (Mischung Richtung Mintgrün) und ohne
// Textur gezeichnet - gleiche Masse, gleiche Drehung wie das gesetzte
// Objekt, aber klar als Vorschau erkennbar. Eingeraast auf dasselbe Raster,
// das place_object() benutzt: Was man sieht, setzt der Klick.
uint32_t mix_rgb(uint32_t a, uint32_t b, float t) {
    auto ch = [&](int shift) {
        const float av = static_cast<float>((a >> shift) & 0xFF);
        const float bv = static_cast<float>((b >> shift) & 0xFF);
        return static_cast<uint32_t>(av * (1.0f - t) + bv * t);
    };
    return (ch(16) << 16) | (ch(8) << 8) | ch(0);
}

void push_ghost_object() {
    if (!g.place_mode || !g.hover_valid) return;
    if (g.sel_prefab < 0 || g.sel_prefab >= static_cast<int>(g.prefabs.size())) return;
    const Prefab& pre = g.prefabs[static_cast<size_t>(g.sel_prefab)];
    const float grid = active_grid();
    const float gx = grid > 0.0f ? std::round(g.hover_pos.x / grid) * grid : g.hover_pos.x;
    const float gz = grid > 0.0f ? std::round(g.hover_pos.z / grid) * grid : g.hover_pos.z;
    const float rot = g.place_rot;
    const float by = base_y_at(gx, gz);
    const float cd = std::cos(rot), sd = std::sin(rot);
    for (const PrefabPart& part : pre.parts) {
        const float dx = part.d.x, dz = part.d.z;
        const math::Vec3 pos{ gx + dx * cd + dz * sd, by + part.d.y,
                              gz - dx * sd + dz * cd };
        g.renderer->push_box(pos, part.s, math::Vec3{ 0, rot, 0 },
                             mix_rgb(part.c, 0x63F58A, 0.55f));
    }
}

// Gelber Platzier-Marker am Cursor (Raster-gross). Im Mal-Modus (Etappe 18e)
// stattdessen ein flaches Quadrat in Pinselgrösse als Brush-Vorschau.
// Etappe 34: dünne Linie aus kurzen Kästen, die dem Gelände folgt (der
// Renderer kennt nur Kästen, keine Linien). lift = Abstand über dem Boden.
void push_ground_line(float ax, float az, float bx, float bz, uint32_t color, float lift, float thick) {
    const float dx = bx - ax, dz = bz - az;
    const float len = std::sqrt(dx * dx + dz * dz);
    if (!(len > 1e-4f) || !std::isfinite(len)) return;
    const int pieces = std::clamp(static_cast<int>(len / 1.0f) + 1, 1, 48);
    const float angle = std::atan2(dx, dz);   // Drehung um y: lange Seite entlang z
    for (int i = 0; i < pieces; ++i) {
        const float t0 = static_cast<float>(i) / pieces, t1 = static_cast<float>(i + 1) / pieces;
        const float mx = ax + dx * (t0 + t1) * 0.5f, mz = az + dz * (t0 + t1) * 0.5f;
        g.renderer->push_box(math::Vec3{ mx, base_y_at(mx, mz) + lift, mz },
                             math::Vec3{ thick, thick, len / pieces + thick }, math::Vec3{ 0, angle, 0 }, color);
    }
}

// XP-Auswahl: gezogenes Rechteck folgt dem Gelände (keine flache 2D-Overlay),
// damit auch auf Höhen die gewählte Fläche sichtbar bleibt.
void push_area_selection_overlay() {
    if (!g.area_selecting) return;
    const float x0 = g.area_anchor_x, x1 = g.area_current_x;
    const float z0 = g.area_anchor_z, z1 = g.area_current_z;
    const uint32_t color = g.settings.colors.value[EditorColorSelection];
    push_ground_line(x0, z0, x1, z0, color, 0.08f, 0.10f);
    push_ground_line(x1, z0, x1, z1, color, 0.08f, 0.10f);
    push_ground_line(x1, z1, x0, z1, color, 0.08f, 0.10f);
    push_ground_line(x0, z1, x0, z0, color, 0.08f, 0.10f);
}

void push_hover_marker() {
    if (!g.hover_valid) return;
    const float cx = g.hover_pos.x, cz = g.hover_pos.z;
    // Etappe 34: lokales Raster um den Cursor (Setzen/Verschieben/Malen),
    // damit Rasterfang und Pinselgröße im 3D sichtbar sind.
    if (g.place_mode || g.move_mode || g.paint_mode || g.height_mode) {
        for (const BrushLine& line : brush_grid_lines(cx, cz, active_grid(), 4))
            push_ground_line(line.a.x, line.a.z, line.b.x, line.b.z,
                             g.settings.colors.value[EditorColorGrid], 0.03f, 0.025f);
    }
    // B2: Wird eine Fläche aufgezogen, zeigt der Umriss die echte Form.
    if (g.stroke_active && brush_shape_is_area(g.brush_shape)) {
        const auto umriss = brush_shape_outline(g.brush_shape,
            {g.stroke_anchor_x, g.stroke_anchor_z}, {g.stroke_last_x, g.stroke_last_z},
            g.paint_size, g.grid);
        const uint32_t farbe = g.stroke_height ? g.settings.colors.value[EditorColorBrushHeight]
                                               : g.settings.colors.value[EditorColorBrushPaint];
        for (size_t i = 1; i < umriss.size(); ++i)
            push_ground_line(umriss[i - 1].x, umriss[i - 1].z, umriss[i].x, umriss[i].z,
                             farbe, 0.09f, 0.10f);
        return;
    }
    if (g.paint_mode) {
        // Rahmen des QUADRATISCHEN Bodenpinsels, an der gerasterten Stelle,
        // an der splat_edit die Fläche tatsächlich anlegt.
        const float s = std::max(g.grid, brush_snap(g.paint_size, g.grid));
        const float px = brush_snap(cx, g.grid), pz = brush_snap(cz, g.grid), hs = s * 0.5f;
        const uint32_t color = (GetKeyState(VK_SHIFT) & 0x8000) ? g.settings.colors.value[EditorColorBrushErase]
                                                              : g.settings.colors.value[EditorColorBrushPaint]; // Radierer rot
        push_ground_line(px - hs, pz - hs, px + hs, pz - hs, color, 0.06f, 0.08f);
        push_ground_line(px + hs, pz - hs, px + hs, pz + hs, color, 0.06f, 0.08f);
        push_ground_line(px + hs, pz + hs, px - hs, pz + hs, color, 0.06f, 0.08f);
        push_ground_line(px - hs, pz + hs, px - hs, pz - hs, color, 0.06f, 0.08f);
        return;
    }
    // Höhenpinsel ist rund (cos-Abfall): Ring mit dem echten Radius + Mitte.
    if (g.height_mode) {
        const float r = brush_height_radius(g.paint_size, g.grid);
        const float px = brush_snap(cx, g.grid), pz = brush_snap(cz, g.grid);
        const uint32_t color = (GetKeyState(VK_SHIFT) & 0x8000) ? g.settings.colors.value[EditorColorBrushSink]
                                                                : g.settings.colors.value[EditorColorBrushHeight]; // Senke blau
        const std::vector<BrushPoint> ring = brush_ring_points(px, pz, r);
        for (size_t i = 0; i < ring.size(); ++i) {
            const BrushPoint& a = ring[i];
            const BrushPoint& b = ring[(i + 1) % ring.size()];
            push_ground_line(a.x, a.z, b.x, b.z, color, 0.08f, 0.09f);
        }
        g.renderer->push_box(math::Vec3{ px, base_y_at(px, pz) + 0.25f, pz },
                             math::Vec3{ 0.12f, 0.5f, 0.12f }, math::Vec3{}, color);
        return;
    }
    if (!g.place_mode) return;
    const float s = g.grid * 0.9f;
    g.renderer->push_box(math::Vec3{ g.hover_pos.x, g.hover_pos.y + 0.06f, g.hover_pos.z },
                         math::Vec3{ s, 0.06f, s }, math::Vec3{}, g.settings.colors.value[EditorColorPlacePreview]);
}

// Etappe 19k.2: Block-Zonen der Karte als rote Flach-Quader sichtbar machen
// (Daten: „blocked" im Karten-JSON, x/z = Mitte, w/h = Größe in Metern).
void push_blocked_zones() {
    const JsonValue* bl = g.map_root.find("blocked");
    if (!bl || !bl->is_arr()) return;
    for (const JsonValue& b : bl->arr) {
        if (!b.is_obj()) continue;
        auto num = [&b](const char* k) {
            const JsonValue* v = b.find(k);
            return v ? static_cast<float>(v->number(0.0)) : 0.0f;
        };
        const float cx = num("x"), cz = num("z"), w = num("w"), h = num("h");
        if (w <= 0.0f || h <= 0.0f) continue;
        const float y = base_y_at(cx, cz);
        g.renderer->push_box(math::Vec3{ cx, y + 0.07f, cz },
                             math::Vec3{ w, 0.14f, h }, math::Vec3{}, g.settings.colors.value[EditorColorBlocked]);
    }
}

// NPCs, Schild-Events und bisher unsichtbare Events erhalten sichtbare,
// eindeutig anklickbare Marker. Gelb markiert die aktuelle Auswahl.
void push_placements() {
    for (const MapMarker& marker : map_markers(g.map_root)) {
        const JsonValue* item = map_marker_item(g.map_root, marker.kind, marker.index);
        if (!item) continue;
        const float x = static_cast<float>(marker.x), z = static_cast<float>(marker.z);
        const float y = base_y_at(x, z) + static_cast<float>(marker.y);
        if (marker.kind == MapMarkerKind::Npc) {
            uint32_t color = g.settings.colors.value[EditorColorNpc];
            if (const JsonValue* c = item->find("color"); c && c->is_num() &&
                std::isfinite(c->number()) && c->number() >= 0.0 && c->number() <= 0xFFFFFF)
                color = static_cast<uint32_t>(c->number());
            g.renderer->push_box({x, y + 0.9f, z}, {0.7f, 1.8f, 0.7f}, {}, color);
            const JsonValue* path = item->find("path");
            if (path && path->is_arr()) for (const JsonValue& p : path->arr) {
                if (!p.is_arr() || p.arr.size() != 2 || !p.arr[0].is_num() || !p.arr[1].is_num() ||
                    !std::isfinite(p.arr[0].number()) || !std::isfinite(p.arr[1].number()) ||
                    std::fabs(p.arr[0].number()) > 1000000.0 || std::fabs(p.arr[1].number()) > 1000000.0) continue;
                const float px = static_cast<float>(p.arr[0].number()), pz = static_cast<float>(p.arr[1].number());
                g.renderer->push_box({px, base_y_at(px, pz) + static_cast<float>(marker.y) + 0.12f, pz},
                                     {0.35f, 0.24f, 0.35f}, {}, g.settings.colors.value[EditorColorNpcPath]);
            }
        } else if (marker.sign) {
            const math::Vec3 rot{0, static_cast<float>(marker.rotation), 0};
            g.renderer->push_box({x, y + 0.65f, z}, {0.18f, 1.3f, 0.18f}, rot, g.settings.colors.value[EditorColorSignPost]);
            g.renderer->push_box({x, y + 1.55f, z}, {1.35f, 0.65f, 0.15f}, rot, g.settings.colors.value[EditorColorSignBoard]);
        } else {
            // Violett = reiner Eventpunkt, nicht notwendigerweise im Spiel sichtbar.
            g.renderer->push_box({x, y + 0.7f, z}, {0.9f, 1.4f, 0.9f}, {}, g.settings.colors.value[EditorColorEvent]);
        }
        if (map_marker_same(g.marker_selection, g.map_root, marker.kind, marker.index, g.map_epoch))
            g.renderer->push_box({x, y + 0.04f, z}, {1.3f, 0.08f, 1.3f}, {}, g.settings.colors.value[EditorColorSelection]);
    }
}

void push_project_start_marker() {
    if (!g.project_start_visible || !g.terrain || !g.terrain->ready()) return;
    const float x = static_cast<float>(g.project_start_x), z = static_cast<float>(g.project_start_z);
    if (!std::isfinite(x) || !std::isfinite(z) || std::fabs(x) > g.terrain->width() * 0.5f ||
        std::fabs(z) > g.terrain->height() * 0.5f) return;
    const float y = base_y_at(x, z);
    g.renderer->push_box({x, y + 0.12f, z}, {1.5f, 0.24f, 1.5f}, {}, g.settings.colors.value[EditorColorProjectStart]);
    g.renderer->push_box({x, y + 0.90f, z}, {0.25f, 1.5f, 0.25f}, {}, g.settings.colors.value[EditorColorProjectStart]);
}

void render_frame() {
    // WM_SIZE kann schon beim Anlegen/Positionieren des Hauptfensters kommen,
    // bevor Viewport und D3D-Renderer bereit sind.
    if (!g.view || !g.renderer) return;
    RECT rc;
    GetClientRect(g.view, &rc);
    const int w = std::max(1, static_cast<int>(rc.right));
    const int h = std::max(1, static_cast<int>(rc.bottom));
    const float aspect = static_cast<float>(w) / static_cast<float>(h);

    const math::Mat4 proj = g.cam_top_down
        ? math::orthographic_lh(editor_ortho_height(g.cam_ortho_height) * aspect,
                                editor_ortho_height(g.cam_ortho_height), 0.1f, 800.0f)
        : math::perspective_fov_lh(math::PI / 3.0f, aspect, 0.1f, 800.0f);
    const math::Mat4 view = math::look_to_lh(g.cam_pos, cam_forward(), cam_up());
    g.renderer->begin_frame(math::mul(view, proj), g.cam_pos);

    if (g.objects) {
        for (int i = 0; i < static_cast<int>(g.objects->arr.size()); ++i) push_object(i);
    }
    push_placements();
    push_project_start_marker();
    if (g.sel_obj >= 0) push_selection_frame(g.sel_obj);
    if (!g.area_selecting)
        for (int index : g.area_selection.objects) push_selection_frame(index);
    push_ghost_object();   // Etappe 19c: Vorschau vor dem Marker
    push_area_selection_overlay();
    push_hover_marker();
    push_blocked_zones();  // Etappe 19k.2: Passierbarkeit sichtbar machen

    g.renderer->end_frame();
}

// ------------------------------------------------------------
//  Hauptschleife
// ------------------------------------------------------------
double qpc_now() {
    static LARGE_INTEGER freq = [] {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return f;
    }();
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    return static_cast<double>(now.QuadPart) / static_cast<double>(freq.QuadPart);
}

bool object_field_focused() {
    const HWND focus = GetFocus();
    return focus && (focus == g.ed_x || focus == g.ed_z || focus == g.ed_rot || focus == g.ed_tex);
}

void update_camera(float dt) {
    // Eingaben in anderen Programmen oder moduslosen Editorfenstern gehören
    // nicht zur Kamera. Auch Objektfelder und ein Drag halten sie still.
    // Etappe 49: während des Playtests ist der Editor gesperrt.
    if (playtest_running()) return;
    if (GetForegroundWindow() != g.main || object_field_focused() || g.dragging) return;
    // Strg+D/C/V/S usw. sind Objekt-/Bearbeitungskürzel, keine Kamerafahrt.
    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) return;
    const bool fast = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    const float speed = fast ? 30.0f : 10.0f;
    const math::Vec3 fwd = g.cam_top_down ? math::Vec3{0.0f, 0.0f, 1.0f}
        : math::Vec3{std::sin(g.cam_yaw), 0.0f, std::cos(g.cam_yaw)};
    const math::Vec3 right = g.cam_top_down ? math::Vec3{1.0f, 0.0f, 0.0f}
        : math::Vec3{std::cos(g.cam_yaw), 0.0f, -std::sin(g.cam_yaw)};
    math::Vec3 move{};
    if (GetAsyncKeyState('W') & 0x8000) move = math::add(move, fwd);
    if (GetAsyncKeyState('S') & 0x8000) move = math::sub(move, fwd);
    if (GetAsyncKeyState('A') & 0x8000) move = math::sub(move, right);
    if (GetAsyncKeyState('D') & 0x8000) move = math::add(move, right);
    if (g.cam_top_down) {
        const float zoom = (GetAsyncKeyState('E') & 0x8000 ? 1.0f : 0.0f) -
                           (GetAsyncKeyState('Q') & 0x8000 ? 1.0f : 0.0f);
        if (zoom != 0.0f) g.cam_ortho_height = editor_ortho_zoom(g.cam_ortho_height, zoom * dt * 2.0f);
    } else {
        if (GetAsyncKeyState('E') & 0x8000) move.y += 1.0f;
        if (GetAsyncKeyState('Q') & 0x8000) move.y -= 1.0f;
    }
    if (move.x != 0.0f || move.y != 0.0f || move.z != 0.0f) {
        move = math::scale(math::normalize(move), speed * dt);
        g.cam_pos = math::add(g.cam_pos, move);
    }
    // Nie unter dem Gelände stecken.
    const float ground = base_y_at(g.cam_pos.x, g.cam_pos.z);
    g.cam_pos.y = std::max(g.cam_pos.y, ground + 1.5f);
}

void update_hover() {
    const EditorViewRay ray = view_ray(g.view, static_cast<int>(g.mouse_x), static_cast<int>(g.mouse_y));
    math::Vec3 hit{};
    g.hover_valid = terrain_hit(ray.origin, ray.direction, hit);
    if (g.hover_valid) g.hover_pos = hit;
}

void handle_shortcuts() {
    // GetAsyncKeyState sieht systemweite Tasten. Projekt-/Tileset-Dialoge und
    // andere Programme dürfen damit nicht versehentlich Objekte verändern.
    if (GetForegroundWindow() != g.main) return;
    if (playtest_running()) return;   // Etappe 49: Editor gesperrt während Playtest
    if (g.props_dlg) return;   // kein Editieren hinter einem offenen Dialog
    if (event_editor_focused()) return;   // Tippen im Event-Editor soll nichts auslösen
    if (script_editor_focused()) return;  // dito für den Script-Editor
    if (material_editor_focused()) return;
    if (database_editor_focused()) return;
    if (soundtest_focused()) return;
    // Etappe 18k: Umbenennen im Kartenbaum - Edit-Control im TreeView aktiv?
    if (g.map_tree && TreeView_GetEditControl(g.map_tree)) return;
    const bool object_editing = object_field_focused();
    // F12: Screenshot für Tests/Doku (einmal pro Tastendruck)
    {
        static bool f12_was = false;
        const bool f12_now = (GetAsyncKeyState(VK_F12) & 0x8000) != 0;
        if (f12_now && !f12_was) {
            static int shot_no = 0;
            ++shot_no;
            g.renderer->request_screenshot("log\\editor_shot_" + std::to_string(shot_no) + ".bmp");
            core::log_info("Screenshot angefordert (#" + std::to_string(shot_no) + ")");
        }
        f12_was = f12_now;
    }
    // Strg+S auch im Objektfeld; bei Fehler nicht mehrfach pro gehaltenem
    // Tastendruck denselben Validierungsdialog öffnen.
    {
        static bool save_was = false;
        const bool save_now = (GetAsyncKeyState(VK_CONTROL) & 0x8000) &&
                              (GetAsyncKeyState('S') & 0x8000);
        if (save_now && !save_was && save_map()) {
            status_mode(L"Gespeichert");
            update_title();
        }
        save_was = save_now;
    }
    // Strg+Z / Strg+Y: Rückgängig und Wiederholen
    {
        const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
        const bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
        static bool z_was = false, y_was = false, h_was = false;
        const bool z_down = (GetAsyncKeyState('Z') & 0x8000) != 0;
        const bool z_now = ctrl && !shift && z_down;
        const bool y_now = ctrl && (GetAsyncKeyState('Y') & 0x8000) != 0;
        // B9: Strg+Umschalt+H zeigt den benannten Verlauf. Bewusst nicht
        // Strg+Umschalt+Z - das erwarten viele als "Wiederholen".
        const bool h_now = ctrl && shift && (GetAsyncKeyState('H') & 0x8000) != 0;
        // Im Editfeld gehört Strg+Z/Y dem Text-Control, nicht der Karte.
        if (!object_editing && z_now && !z_was) undo_action();
        if (!object_editing && y_now && !y_was) redo_action();
        if (h_now && !h_was) PostMessageW(g.main, WM_COMMAND, ID_MENU_UNDO_HISTORY, 0);
        z_was = z_now;
        y_was = y_now;
        h_was = h_now;
    }
    // B2: Strg+X/C/V (Ausschneiden/Kopieren/Einfügen) und Entf für Marker.
    // Im Editfeld gehören die Kürzel dem Text-Control; Entf löscht nur dann
    // einen Marker, wenn kein Objekt gewählt ist (Objekt-Entf steht unten).
    {
        const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
        static bool x_was = false, c_was = false, v_was = false, del_was = false;
        const bool x_now = ctrl && (GetAsyncKeyState('X') & 0x8000) != 0;
        const bool c_now = ctrl && (GetAsyncKeyState('C') & 0x8000) != 0;
        const bool v_now = ctrl && (GetAsyncKeyState('V') & 0x8000) != 0;
        const bool del_now = (GetAsyncKeyState(VK_DELETE) & 0x8000) != 0;
        if (!object_editing && x_now && !x_was) {
            if (!g.area_selection.empty()) cut_area_selection();
            else edit_cut_marker();
        }
        if (!object_editing && c_now && !c_was) {
            if (!g.area_selection.empty()) copy_area_selection();
            else edit_copy_marker();
        }
        if (!object_editing && v_now && !v_was) {
            if (g.area_clipboard.has_value()) paste_area_selection();
            else edit_paste_marker();
        }
        if (!object_editing && g.sel_obj < 0 && g.area_selection.empty() && del_now && !del_was)
            edit_delete_marker();
        x_was = x_now; c_was = c_now; v_was = v_now; del_was = del_now;
    }
    // 3D-Kartenbau: Strg+D dupliziert ueber den vorhandenen Undo-/Auswahlpfad,
    // Strg+0 wechselt die Projektion, F zentriert Objekt oder Event/NPC.
    {
        const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
        static bool duplicate_was = false, top_was = false, focus_was = false;
        const bool duplicate_now = ctrl && (GetAsyncKeyState('D') & 0x8000) != 0;
        const bool top_now = ctrl && (GetAsyncKeyState('0') & 0x8000) != 0;
        const bool focus_now = !ctrl && (GetAsyncKeyState('F') & 0x8000) != 0;
        if (!object_editing && duplicate_now && !duplicate_was) {
            if (g.sel_obj >= 0) PostMessageW(g.main, WM_COMMAND, ID_CTX_DUP, 0);
            else if (!g.area_selection.empty()) duplicate_area_selection();
        }
        if (!object_editing && top_now && !top_was)
            PostMessageW(g.main, WM_COMMAND, ID_MENU_TOP_DOWN, 0);
        if (!object_editing && focus_now && !focus_was)
            PostMessageW(g.main, WM_COMMAND, ID_MENU_FOCUS_SELECTION, 0);
        duplicate_was = duplicate_now;
        top_was = top_now;
        focus_was = focus_now;
    }

    // Etappe 18e: Pinselgrösse im Mal-Modus mit +/- (auch Zehnertastatur).
    // Etappe 18l: auch im Höhen-Modus (Pinsel ist dort der Berg-Radius).
    if ((g.paint_mode || g.height_mode) && !object_editing) {
        static bool plus_was = false, minus_was = false;
        const bool plus_now  = (GetAsyncKeyState(VK_ADD) & 0x8000) ||
                               (GetAsyncKeyState(VK_OEM_PLUS) & 0x8000);
        const bool minus_now = (GetAsyncKeyState(VK_SUBTRACT) & 0x8000) ||
                               (GetAsyncKeyState(VK_OEM_MINUS) & 0x8000);
        if (plus_now && !plus_was) {
            g.paint_size = std::min(64.0f, g.paint_size + std::max(1.0f, g.grid));
            status_mode((g.height_mode
                             ? L"Höhe malen: Pinsel " +
                                   std::to_wstring(static_cast<int>(g.paint_size)) +
                                   L" m | Shift = Senke"
                             : L"Boden malen: " + utf8_to_wide(g.paint_tex) +
                                   L" | Pinsel " +
                                   std::to_wstring(static_cast<int>(g.paint_size)) +
                                   L" m | Shift = Radierer")
                            .c_str());
        }
        if (minus_now && !minus_was) {
            g.paint_size = std::max(g.grid, g.paint_size - std::max(1.0f, g.grid));
            status_mode((g.height_mode
                             ? L"Höhe malen: Pinsel " +
                                   std::to_wstring(static_cast<int>(g.paint_size)) +
                                   L" m | Shift = Senke"
                             : L"Boden malen: " + utf8_to_wide(g.paint_tex) +
                                   L" | Pinsel " +
                                   std::to_wstring(static_cast<int>(g.paint_size)) +
                                   L" m | Shift = Radierer")
                            .c_str());
        }
        plus_was = (GetAsyncKeyState(VK_ADD) & 0x8000) != 0 ||
                   (GetAsyncKeyState(VK_OEM_PLUS) & 0x8000) != 0;
        minus_was = (GetAsyncKeyState(VK_SUBTRACT) & 0x8000) != 0 ||
                    (GetAsyncKeyState(VK_OEM_MINUS) & 0x8000) != 0;
    }

    // Etappe 17h: F-Tasten für die Werkzeugleiste (wie im Menü vermerkt).
    {
        static bool f1w = false, f2w = false, f3w = false, f4w = false, f5w = false;
        static bool f6w = false, f7w = false, f8w = false, f9w = false, f10w = false, f11w = false;
        struct { int vk; bool* was; } fkeys[] = {
            { VK_F1,  &f1w },  { VK_F2,  &f2w },  { VK_F3,  &f3w },
            { VK_F4,  &f4w },  { VK_F5,  &f5w },  { VK_F6,  &f6w },
            { VK_F7,  &f7w },  { VK_F8,  &f8w },  { VK_F9,  &f9w },
            { VK_F10, &f10w }, { VK_F11, &f11w },
        };
        for (auto& k : fkeys) {
            const bool now = (GetAsyncKeyState(k.vk) & 0x8000) != 0;
            if (now && !*k.was) {
                switch (k.vk) {
                    case VK_F1:
                        // B9: Umschalt+F1 springt direkt zur Kürzel-Übersicht.
                        if (GetKeyState(VK_SHIFT) & 0x8000) {
                            PostMessageW(g.main, WM_COMMAND, ID_MENU_SHORTCUTS, 0);
                            break;
                        }
                        // B9: F1 erklärt das Fenster, das vorne ist. Hauptfenster
                        // und unbekannte Fenster bleiben beim allgemeinen Text.
                        {
                            const int index = help_context_for_window(GetForegroundWindow());
                            if (index >= 0) open_help_context(index);
                            else PostMessageW(g.main, WM_COMMAND, ID_MENU_HELP, 0);
                        }
                        break;
                    case VK_F2:
                        if (g.cur_map >= 0) PostMessageW(g.main, WM_COMMAND, ID_MENU_MAPPROPS, 0);
                        break;
                    case VK_F3:  PostMessageW(g.main, WM_COMMAND, ID_MENU_MATERIALS, 0); break;
                    case VK_F4:
                        // B8: Umschalt+F4 stellt die Optionen ein, F4 startet sofort.
                        PostMessageW(g.main, WM_COMMAND,
                                     (GetKeyState(VK_SHIFT) & 0x8000) ? ID_MENU_PLAYTEST_OPTIONS
                                                                      : ID_MENU_PLAYTEST, 0);
                        break;
                    case VK_F5:  PostMessageW(g.main, WM_COMMAND, ID_MENU_PLACEMENT, 0); break;
                    case VK_F6:  PostMessageW(g.main, WM_COMMAND, ID_MENU_EVENTS, 0); break;
                    case VK_F7:  PostMessageW(g.main, WM_COMMAND, ID_MENU_TILESET, 0); break;
                    case VK_F8:  PostMessageW(g.main, WM_COMMAND, ID_MENU_SOUNDTEST, 0); break;
                    case VK_F9:  PostMessageW(g.main, WM_COMMAND, ID_MENU_DATABASE, 0); break;
                    case VK_F10: PostMessageW(g.main, WM_COMMAND, ID_MENU_PROBLEMS, 0); break;
                    case VK_F11: PostMessageW(g.main, WM_COMMAND, ID_MENU_SCRIPTS, 0); break;
                }
            }
            *k.was = now;
        }
    }
    // Etappe 19c: R dreht im Setzen-Modus (ohne Auswahl) die Vorschau in
    // 15-Grad-Schritten, sonst wie bisher das ausgewählte Objekt.
    {
        static bool r_was = false;
        const bool r_now = (GetAsyncKeyState('R') & 0x8000) != 0;
        if (!object_editing && r_now && !r_was) {
            // Shift+R dreht in 5-Grad-Schritten statt 15/30 Grad.
            const bool fein = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
            const float schritt = fein ? math::PI / 36.0f : math::PI / 12.0f;
            if (g.place_mode && g.sel_obj < 0) {
                g.place_rot += schritt;
                if (g.place_rot >= 2.0f * math::PI) g.place_rot -= 2.0f * math::PI;
                status_mode((L"Vorschau-Drehung " +
                             std::to_wstring(static_cast<int>(
                                 g.place_rot * 180.0f / 3.14159265f)) +
                             L"° | R = weiter drehen | Klick = setzen").c_str());
            } else if (g.sel_obj >= 0) {
                rotate_selected(fein ? math::PI / 36.0f : math::PI / 6.0f);
            }
        }
        r_was = r_now;
    }
    // Etappe 34: Pfeiltasten schieben das gewählte Objekt um eine
    // Rasterzelle (nur bei Fokus in der 3D-Ansicht, damit Listen/Baum ihre
    // Pfeil-Navigation behalten). Richtung relativ zur Kamera, jeder Druck
    // ist ein Undo-Schritt.
    {
        static bool left_was = false, right_was = false, up_was = false, down_was = false;
        const bool l = (GetAsyncKeyState(VK_LEFT) & 0x8000) != 0, r = (GetAsyncKeyState(VK_RIGHT) & 0x8000) != 0;
        const bool u = (GetAsyncKeyState(VK_UP) & 0x8000) != 0, d = (GetAsyncKeyState(VK_DOWN) & 0x8000) != 0;
        int sx = 0, sz = 0;   // Bildschirmrichtung: rechts/vorn
        if (l && !left_was) sx = -1;
        if (r && !right_was) sx = 1;
        if (u && !up_was) sz = 1;
        if (d && !down_was) sz = -1;
        left_was = l; right_was = r; up_was = u; down_was = d;
        if ((sx || sz) && !object_editing && GetFocus() == g.view && !g.dragging) {
            // Kamera-Blick auf die nächste Weltachse runden (wie Kachel-Editoren).
            // In der Draufsicht ist Bild-oben Welt+Z, nicht die senkrechte
            // Blickrichtung — sonst liefen Pfeiltasten nach unten.
            const math::Vec3 f = g.cam_top_down ? math::Vec3{0.0f, 0.0f, 1.0f}
                                                : cam_forward();
            const bool along_z = std::fabs(f.z) >= std::fabs(f.x);
            const int fwd_x = along_z ? 0 : (f.x > 0 ? 1 : -1), fwd_z = along_z ? (f.z > 0 ? 1 : -1) : 0;
            const int right_x = fwd_z, right_z = -fwd_x;   // linkshändig: rechts = (fz, -fx)
            const int wx = sx * right_x + sz * fwd_x, wz = sx * right_z + sz * fwd_z;
            const double grid = active_nudge_grid();
            if (g.sel_obj >= 0 && g.objects &&
                g.sel_obj < static_cast<int>(g.objects->arr.size()) &&
                resolve_object_edits() && g.objects && g.sel_obj >= 0 &&
                g.sel_obj < static_cast<int>(g.objects->arr.size())) {
                JsonValue& object = g.objects->arr[static_cast<size_t>(g.sel_obj)];
                const JsonValue original = object;
                ObjectDragEdit edit = object_drag_prepare(object, original, wx * grid, wz * grid, grid);
                if (edit.ok && edit.changed) {
                    push_undo("Objekt mit Pfeiltaste verschoben");
                    object = std::move(edit.value);
                    g.dirty = true;
                    sync_property_fields();
                    sync_object_list();
                    update_title();
                    status_mode(L"Objekt um eine Rasterzelle verschoben");
                }
            } else if (g.sel_obj < 0 && g.marker_selection.kind != MapMarkerKind::None &&
                       g.marker_selection.map_epoch == g.map_epoch) {
                double x = 0.0, z = 0.0;
                bool changed = false;
                if (map_marker_nudge_target(g.map_root, g.marker_selection.kind,
                                            g.marker_selection.index, wx, wz, grid,
                                            x, z, changed) && changed) {
                    push_undo("Event/NPC mit Pfeiltaste verschoben");
                    if (map_marker_move(g.map_root, g.marker_selection.kind,
                                        g.marker_selection.index, x, z)) {
                        g.marker_selection = map_marker_select(g.map_root, g.marker_selection.kind,
                                                               g.marker_selection.index, g.map_epoch);
                        g.dirty = true;
                        update_title();
                        status_mode(L"Event/NPC um eine Rasterzelle verschoben");
                    }
                }
            }
        }
    }
    if (g.sel_obj >= 0 || !g.area_selection.empty()) {
        static bool del_was = false;
        const bool del_now = (GetAsyncKeyState(VK_DELETE) & 0x8000) != 0;
        if (!object_editing && del_now && !del_was) {
            if (!g.area_selection.empty()) delete_area_selection();
            else delete_selected();
        }
        del_was = del_now;
    }

    // Etappe 18a: Esc = Auswahl aufheben, Enter = Eigenschaften übernehmen.
    {
        static bool esc_was = false, ent_was = false;
        const bool esc_now = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
        const bool ent_now = (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0;
        if (esc_now && !esc_was) {
            const bool had_marker = g.marker_selection.kind != MapMarkerKind::None;
            const bool had_area = !g.area_selection.empty() || g.area_selecting;
            if (had_area) {
                g.area_selecting = false;
                g.area_selection = {};
                if (GetCapture() == g.view) ReleaseCapture();
            }
            if ((g.sel_obj >= 0 && select_object(-1)) || had_marker || had_area) {
                g.marker_selection = {};
                status_mode(L"Auswahl aufgehoben");
                core::log_info("Auswahl aufgehoben (Esc)");
            }
        }
        if (ent_now && !ent_was && g.sel_obj >= 0 && apply_property_fields()) {
            update_title();
            status_mode(L"Eigenschaften übernommen");
            core::log_info("Eigenschaften übernommen (Enter)");
        }
        esc_was = esc_now;
        ent_was = ent_now;
    }

    // G schaltet das Raster um: 1 / 0,5 / 0,25 / wirklich aus (kein Fang).
    {
        static bool g_was = false;
        const bool g_now = (GetAsyncKeyState('G') & 0x8000) != 0;
        if (!object_editing && g_now && !g_was) {
            const float steps[3] = { 1.0f, 0.5f, 0.25f };
            if (g.grid_off) {
                g.grid_off = false;
                g.grid = steps[0];
            } else {
                int idx = 2;
                for (int i = 0; i < 3; ++i) {
                    if (std::abs(g.grid - steps[i]) < 1e-4f) { idx = i; break; }
                }
                if (idx == 2) g.grid_off = true;
                else g.grid = steps[idx + 1];
            }
            if (g.grid_off) {
                status_mode(L"Raster aus — Objekte und Pinsel folgen frei dem Cursor");
                core::log_info("Raster ausgeschaltet");
            } else {
                wchar_t buf[64];
                std::swprintf(buf, 64, L"Raster: %.2f m", g.grid);
                status_mode(buf);
                core::log_info("Raster umgeschaltet: " +
                               std::to_string(static_cast<int>(g.grid * 100)) + " cm");
            }
        }
        g_was = g_now;
    }
}

// ------------------------------------------------------------
//  Hauptfenster
// ------------------------------------------------------------
LRESULT CALLBACK main_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    // MessageBox pumpt eine verschachtelte Nachrichtenschleife. Bereits
    // gepostete Auswahl-/Menüaktionen dürfen während der Datenentscheidung
    // weder die Karte wechseln noch das vorbereitete Objekt ersetzen.
    if (g.data_prompt_active) {
        switch (msg) {
            case WM_RECONCILE_OBJECT_SELECTION:
                g.object_selection_queued = false;
                g.object_selection_delayed = true;
                return 0;
            case WM_RECONCILE_MAP_SELECTION:
                g.map_selection_queued = false;
                g.map_selection_delayed = true;
                return 0;
            case WM_REBUILD_MAP_MENU:
                g.map_menu_delayed = true;
                return 0;
            case WM_TREE_ACTION:
                // Nach der Rückfrage erneut zustellen; Identität und Auswahl
                // werden erst nach dem Kartenabgleich geprüft.
                g.map_action_queued = false;
                return 0;
            case WM_OBJECT_LIST_FOCUS: case WM_OBJECT_LIST_CONTEXT: case WM_OBJECT_LIST_SORT:
            case WM_MARKER_LIST_FOCUS: case WM_MARKER_LIST_OPEN:
            case WM_TREE_RENAME_WARNING:
            case WM_COMMAND: case WM_CONTEXTMENU: case WM_CLOSE:
            case WM_LBUTTONDOWN: case WM_MOUSEMOVE:
                return 0;
            case WM_NOTIFY: {
                const NMHDR* nm = reinterpret_cast<const NMHDR*>(lp);
                if (!nm) return 0;
                if (nm->idFrom == IDC_MAPTREE && nm->hwndFrom == g.map_tree) {
                    if (nm->code == TVN_SELCHANGING || nm->code == TVN_BEGINLABELEDIT) return TRUE;
                    if (nm->code == TVN_SELCHANGED) g.map_selection_delayed = true;
                } else if (nm->idFrom == IDC_OBJ_LIST && nm->code == LVN_ITEMCHANGED) {
                    g.object_selection_delayed = true;
                } else if (nm->idFrom == IDC_MARKER_LIST && nm->code == LVN_ITEMCHANGED) {
                    // Etappe 38: kein Kamerafokus, während ein Dialog offen ist.
                }
                return 0;
            }
            case WM_DROPFILES:
                DragFinish(reinterpret_cast<HDROP>(wp));
                return 0;
            default: break;
        }
    }
    switch (msg) {
        case WM_TREE_RENAME_WARNING:
            if (wp == 1)
                data_prompt(g.main, L"Der Kartenname ist im JSON mehrfach vorhanden und kann hier nicht eindeutig geändert werden.",
                            L"Karte umbenennen", MB_OK | MB_ICONWARNING);
            else if (wp == 2)
                data_prompt(g.main, L"Bitte zuerst den Event-Editor schließen; der Kartenname fehlt im JSON.",
                            L"Karte umbenennen", MB_OK | MB_ICONINFORMATION);
            return 0;
        case WM_RECONCILE_OBJECT_SELECTION: {
            g.object_selection_queued = false;
            if (g.syncing_object_list || g.object_selection_resolving) return 0;
            // Alle LVN_ITEMCHANGED-Meldungen derselben Geste sind vorbei.
            // Auch MessageBox und Listen-Neubau laufen erst jetzt, außerhalb
            // des ListView-Callbacks. Bei Abbruch die alte Auswahl herstellen.
            g.object_selection_resolving = true;
            const int next = object_list_selected();
            if (next != g.sel_obj) {
                if (select_object(next)) status_mode(next >= 0 ? L"Ausgewählt (Liste)" : L"Auswahl aufgehoben");
                else restore_object_list_selection();
            }
            g.object_selection_resolving = false;
            return 0;
        }
        case WM_OBJECT_LIST_FOCUS:
            if (static_cast<int>(wp) - 1 == g.sel_obj && g.sel_obj >= 0)
                SendMessageW(h, WM_COMMAND, ID_CTX_FOCUS, 0);
            return 0;
        case WM_OBJECT_LIST_CONTEXT:
            if (static_cast<int>(wp) - 1 == g.sel_obj)
                TrackPopupMenu(g.ctx_obj, TPM_RIGHTBUTTON, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), 0, h, nullptr);
            return 0;
        case WM_OBJECT_LIST_SORT: {
            const int column = static_cast<int>(wp);
            if (column < 0 || column > 5) return 0;
            if (g.obj_sort_col == column) g.obj_sort_asc = !g.obj_sort_asc;
            else { g.obj_sort_col = column; g.obj_sort_asc = true; }
            sync_object_list();
            status_mode(g.obj_sort_asc ? L"Objektliste aufsteigend sortiert"
                                       : L"Objektliste absteigend sortiert");
            return 0;
        }
        case WM_MARKER_LIST_FOCUS: {
            EventNpcKind kind;
            std::size_t index = 0;
            if (event_npc_decode(static_cast<std::intptr_t>(wp), kind, index))
                focus_marker(kind, index);
            return 0;
        }
        case WM_MARKER_LIST_OPEN: {
            EventNpcKind kind;
            std::size_t index = 0;
            if (event_npc_decode(static_cast<std::intptr_t>(wp), kind, index)) {
                focus_marker(kind, index);
                open_marker_editor(kind, index);
            }
            return 0;
        }
        case WM_RECONCILE_MAP_SELECTION: {
            g.map_selection_queued = false;
            if (g.map_selection_resolving) return 0;
            if (g.props_dlg) {
                g.map_action = {};
                maptree_select_current();
                return 0;
            }
            const int next = maptree_selected();
            if (next >= 0 && next != g.cur_map) {
                g.map_selection_resolving = true;
                if (load_map(next)) {
                    sync_object_list();
                    sync_property_fields();
                    update_title();
                    status_mode(L"Karte geladen");
                } else {
                    maptree_select_current();
                }
                g.map_selection_resolving = false;
            }
            maptree_schedule_action();
            return 0;
        }
        case WM_REBUILD_MAP_MENU:
            rebuild_map_menu();
            return 0;
        case WM_GETMINMAXINFO: {
            if (!lp) break;
            const unsigned dpi = main_layout_dpi(GetDpiForWindow(h));
            DWORD style = static_cast<DWORD>(GetWindowLongPtrW(h, GWL_STYLE));
            const DWORD ex_style = static_cast<DWORD>(GetWindowLongPtrW(h, GWL_EXSTYLE));
            if (!style) style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
            RECT frame{0, 0, main_layout_scale(700, dpi), main_layout_scale(360, dpi)};
            if (!AdjustWindowRectExForDpi(&frame, style, TRUE, ex_style, dpi))
                AdjustWindowRectEx(&frame, style, TRUE, ex_style);
            int min_w = std::max(1, static_cast<int>(frame.right - frame.left));
            int min_h = std::max(1, static_cast<int>(frame.bottom - frame.top));
            EventLayoutRect work{};
            if (event_view_work_area(h, nullptr, work)) {
                min_w = std::min(min_w, std::max(1, work.right - work.left));
                min_h = std::min(min_h, std::max(1, work.bottom - work.top));
            }
            MINMAXINFO* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            mmi->ptMinTrackSize.x = min_w;
            mmi->ptMinTrackSize.y = min_h;
            return 0;
        }
        case WM_DPICHANGED: {
            if (!lp) break;
            cancel_splitter_drag();
            main_set_dpi(LOWORD(wp));
            EventLayoutRect target = event_view_rect(*reinterpret_cast<const RECT*>(lp)), work{};
            if (event_view_work_area(h, reinterpret_cast<const RECT*>(lp), work))
                target = event_layout_fit(work, target);
            SetWindowPos(h, nullptr, target.left, target.top, target.right - target.left,
                         target.bottom - target.top, SWP_NOZORDER | SWP_NOACTIVATE);
            layout_children();
            main_panel_reveal(g.palette, GetFocus());
            main_panel_reveal(g.inspector, GetFocus());
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT paint{};
            HDC dc = BeginPaint(h, &paint);
            const MainRect& split = g.main_layout.splitter;
            if (split.w > 0 && split.h > 0) {
                RECT line{split.x, split.y, split.x + split.w, split.y + split.h};
                DrawEdge(dc, &line, EDGE_ETCHED, BF_TOP | BF_BOTTOM);
                const int half = std::min(split.w / 3, main_layout_scale(18, g.main_dpi));
                const int cx = split.x + split.w / 2, cy = split.y + split.h / 2;
                HPEN pen = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_BTNSHADOW));
                HGDIOBJ old = SelectObject(dc, pen);
                MoveToEx(dc, cx - half, cy, nullptr); LineTo(dc, cx + half, cy);
                SelectObject(dc, old);
                DeleteObject(pen);
            }
            EndPaint(h, &paint);
            return 0;
        }
        case WM_SETCURSOR: {
            if (LOWORD(lp) != HTCLIENT) break;
            POINT point{};
            GetCursorPos(&point);
            ScreenToClient(h, &point);
            if (g.splitter_drag || main_rect_contains(g.main_layout.splitter, point.x, point.y)) {
                SetCursor(LoadCursorW(nullptr, IDC_SIZENS));
                return TRUE;
            }
            break;
        }
        case WM_LBUTTONDOWN: {
            const int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
            if (!g.props_dlg && main_rect_contains(g.main_layout.splitter, x, y)) {
                cancel_object_drag();
                g.splitter_drag = true;
                g.splitter_grab = y - g.main_layout.splitter.y;
                SetCapture(h);
                if (GetCapture() != h) g.splitter_drag = false;
                return 0;
            }
            break;
        }
        case WM_MOUSEMOVE:
            if (g.splitter_drag) {
                if (GetCapture() != h) { g.splitter_drag = false; return 0; }
                RECT client{}, status{};
                GetClientRect(h, &client);
                GetWindowRect(g.status, &status);
                g.wanted_map_height = main_map_height_for_split(
                    static_cast<int>(client.right), static_cast<int>(client.bottom), toolbar_height(),
                    static_cast<int>(status.bottom - status.top), GET_Y_LPARAM(lp) - g.splitter_grab,
                    g.main_dpi);
                // Nur die linke Spalte ändert sich; keine D3D-Swapchain neu anlegen.
                layout_children(false);
                return 0;
            }
            break;
        case WM_LBUTTONUP:
            if (g.splitter_drag) { cancel_splitter_drag(); return 0; }
            break;
        case WM_CAPTURECHANGED:
            g.splitter_drag = false;
            return 0;
        case WM_CANCELMODE:
            cancel_splitter_drag();
            break;
        case WM_SIZE:
            if (wp != SIZE_MINIMIZED) {
                layout_children();
                // Etappe 18j: sofort einen frischen Frame zeichnen. Sonst zeigt
                // DWM den alten (falsch skalierten) Frame oder undefinierten
                // Backbuffer-Inhalt, bis die Hauptschleife wieder läuft.
                static bool in_size = false;
                if (!in_size) {
                    in_size = true;
                    render_frame();
                    in_size = false;
                }
            }
            return 0;

        // Etappe 18j: Beim Ziehen der Fensterkante/Vollbild-Umschalten läuft
        // die Modalschleife von Windows - unsere Render-Schleife pausiert dann.
        // Neue Flächen blieben schwarz oder zeigten das Fenster dahinter
        // (im Test: das Spielfenster). Ein 16-ms-Timer rendert weiter.
        case WM_ENTERSIZEMOVE:
            SetTimer(h, IDT_RESIZE, 16, nullptr);
            g.resize_ticks = 0;
            return 0;

        case WM_EXITSIZEMOVE:
            KillTimer(h, IDT_RESIZE);
            layout_children();
            render_frame();
            // Beleg für Live-Tests: hat der Timer während der Windows-
            // Modalschleife tatsächlich Bilder geliefert?
            core::log_info("Resize-Timer: " + std::to_string(g.resize_ticks) +
                           " Frames während des Ziehens gerendert");
            return 0;

        case WM_TIMER:
            if (wp == IDT_RESIZE && !g.props_dlg) {
                // Das Layout wird bereits durch WM_SIZE aktualisiert. Hier nur
                // zeichnen, damit die Swapchain nicht bei jedem Tick neu
                // erzeugt wird, obwohl sich ihre Grösse gar nicht geändert hat.
                render_frame();
                ++g.resize_ticks;
                return 0;
            }
            break;

        case WM_DROPFILES: {
            // Etappe 18a: PNG/BMP ins Fenster ziehen = Textur importieren.
            HDROP drop = reinterpret_cast<HDROP>(wp);
            wchar_t wpath[MAX_PATH]{};
            const UINT n = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
            int imports = 0;
            for (UINT i = 0; i < n; ++i) {
                if (DragQueryFileW(drop, i, wpath, MAX_PATH) == 0) continue;
                std::wstring wv(wpath);
                const std::string path = wide_to_utf8(wv);
                std::string lower = path;
                for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                const bool ok_ext = lower.size() >= 4 &&
                    (lower.compare(lower.size() - 4, 4, ".png") == 0 ||
                     lower.compare(lower.size() - 4, 4, ".bmp") == 0);
                if (!ok_ext) {
                    core::log_warn("Drag&Drop übersprungen (kein PNG/BMP): " + path);
                    continue;
                }
                std::string name;
                if (mat_import_file(path, name)) {
                    ++imports;
                    status_mode((L"Importiert: " + utf8_to_wide(name)).c_str());
                }
            }
            DragFinish(drop);
            if (imports > 0) core::log_info("Drag&Drop: " +
                                  std::to_string(imports) + " Textur(en) importiert");
            return 0;
        }

        case WM_SETFOCUS:
            SetFocus(g.view);
            return 0;

        // B2: Bearbeiten-Einträge passend zur Auswahl/Ablage aktivieren.
        case WM_INITMENUPOPUP:
            if (reinterpret_cast<HMENU>(wp) == g.menu_edit) { edit_menu_update(); return 0; }
            break;

        case WM_COMMAND: {
            if (g.props_dlg) return 0;   // kein Menü-Kommando hinter Dialog
            const int id = LOWORD(wp);
            const int code = HIWORD(wp);
            switch (id) {
                case ID_MENU_SAVE:
                    if (save_map()) {
                        status_mode(L"Gespeichert");
                        update_title();
                    }
                    return 0;
                case ID_MENU_EXIT:
                    PostMessageW(h, WM_CLOSE, 0, 0);
                    return 0;
                // B2: Bearbeiten-Menü.
                case ID_MENU_EDIT_UNDO:   undo_action(); return 0;
                case ID_MENU_EDIT_REDO:   redo_action(); return 0;
                case ID_MENU_EDIT_CUT:
                    if (!g.area_selection.empty()) cut_area_selection(); else edit_cut_marker();
                    return 0;
                case ID_MENU_EDIT_COPY:
                    if (!g.area_selection.empty()) copy_area_selection(); else edit_copy_marker();
                    return 0;
                case ID_MENU_EDIT_PASTE:
                    if (g.area_clipboard.has_value()) paste_area_selection(); else edit_paste_marker();
                    return 0;
                case ID_MENU_EDIT_DELETE:
                    if (!g.area_selection.empty()) delete_area_selection(); else edit_delete_marker();
                    return 0;
                case ID_MENU_LAYER_TERRAIN:
                case ID_MENU_LAYER_OBJECTS:
                case ID_MENU_LAYER_EVENTS: {
                    // Startwerkzeug über den bestehenden Knopf-Pfad, damit
                    // Statuszeile, Pinseltextur und Log wie gewohnt laufen.
                    const auto layer = static_cast<EditorLayer>(id - ID_MENU_LAYER_TERRAIN);
                    static const int tool_buttons[6] = {0, IDC_BTN_PLACE, IDC_BTN_SELECT, IDC_BTN_MOVE,
                                                        IDC_BTN_PAINT, IDC_BTN_HEIGHT};
                    if (layer == EditorLayer::Events) g.layer = EditorLayer::Events; // vor set_mode(2)
                    SendMessageW(h, WM_COMMAND, tool_buttons[editor_layer_start_tool(layer)], 0);
                    if (layer == EditorLayer::Events)
                        status_mode(L"Modus Events: Objekt wählen | F5 NPCs/Schilder | F6 Event-Editor");
                    return 0;
                }
                case ID_MENU_SCALE_NEAR:
                case ID_MENU_SCALE_MID:
                case ID_MENU_SCALE_FAR:
                    set_camera_top_down(false); // Maßstab-Menü steuert die Perspektive
                    if (g.cur_map >= 0) {
                        const float span = g.terrain && g.terrain->ready()
                            ? std::max(g.terrain->width(), g.terrain->height()) : 240.0f;
                        const EditorScaleView view = editor_scale_view(id - ID_MENU_SCALE_NEAR, span);
                        // Position in der Ebene bleibt; nur Höhe und Neigung wie XP-Zoom.
                        const float ground = g.terrain && g.terrain->ready()
                            ? g.terrain->height_at(g.cam_pos.x, g.cam_pos.z) : 0.0f;
                        g.cam_pos.y = ground + view.height;
                        g.cam_pitch = view.pitch;
                        g.scale_index = id - ID_MENU_SCALE_NEAR;   // B9: Maßstab merken
                        CheckMenuRadioItem(g.menu_scale, ID_MENU_SCALE_NEAR, ID_MENU_SCALE_FAR, id, MF_BYCOMMAND);
                    }
                    return 0;
                case ID_MENU_RESETCAM:
                    set_camera_top_down(false);
                    if (g.cur_map >= 0) {
                        const float span = g.terrain && g.terrain->ready()
                            ? std::max(g.terrain->width(), g.terrain->height()) : 240.0f;
                        g.cam_pos = math::Vec3{ 0.0f, span * 0.10f + 8.0f, span * 0.18f };
                        g.cam_yaw = math::PI;
                        g.cam_pitch = -0.5f;
                    }
                    return 0;
                case ID_MENU_TOP_DOWN:
                    set_camera_top_down(!g.cam_top_down);
                    return 0;
                case ID_MENU_FOCUS_SELECTION:
                    if (object_viewable(g.sel_obj)) {
                        SendMessageW(h, WM_COMMAND, ID_CTX_FOCUS, 0);
                    } else {
                        MapMarker marker;
                        if (g.marker_selection.kind != MapMarkerKind::None &&
                            map_marker_read(g.map_root, g.marker_selection.kind, g.marker_selection.index, marker)) {
                            const float x = static_cast<float>(marker.x), z = static_cast<float>(marker.z);
                            focus_camera_point(x, z, base_y_at(x, z) + static_cast<float>(marker.y));
                            status_mode(L"Event/NPC zentriert");
                        } else if (g.hover_valid) {
                            focus_camera_point(g.hover_pos.x, g.hover_pos.z, g.hover_pos.y);
                            status_mode(L"Kartenposition zentriert");
                        } else {
                            status_mode(L"Keine Auswahl oder Kartenposition zum Zentrieren");
                        }
                    }
                    return 0;
                case ID_MENU_INSPECTOR:
                    // B1: rechte Spalte ausblenden gibt dem Viewport die Breite.
                    g.settings.inspector_visible = !g.settings.inspector_visible;
                    settings_sync_inspector_menu();
                    layout_children();
                    main_panel_reveal(g.palette, GetFocus());
                    settings_save();
                    return 0;
                case ID_MENU_SIDE_WIDER:
                case ID_MENU_SIDE_NARROWER: {
                    // B1: Seitenleisten in 96-dpi-Schritten verstellen. 0 heißt
                    // "automatisch" - dann zuerst die Istbreite übernehmen.
                    const int schritt = (id == ID_MENU_SIDE_WIDER ? 20 : -20);
                    const int links = g.settings.left_width > 0 ? g.settings.left_width
                        : event_layout_rescale(g.main_layout.palette.w, g.main_dpi, 96);
                    const int rechts = g.settings.right_width > 0 ? g.settings.right_width
                        : event_layout_rescale(g.main_layout.inspector.w, g.main_dpi, 96);
                    g.settings.left_width = std::clamp(links + schritt,
                        EDITOR_LEFT_MIN, EDITOR_LEFT_MAX);
                    g.settings.right_width = std::clamp(rechts + schritt,
                        EDITOR_RIGHT_MIN, EDITOR_RIGHT_MAX);
                    layout_children();
                    main_panel_reveal(g.palette, GetFocus());
                    main_panel_reveal(g.inspector, GetFocus());
                    settings_save();
                    return 0;
                }
                case ID_MENU_MAPS_MORE:
                case ID_MENU_PALETTE_MORE:
                case ID_MENU_LAYOUT_RESET: {
                    if (id == ID_MENU_LAYOUT_RESET) {
                        g.wanted_map_height = MAIN_DEFAULT_MAP_HEIGHT;
                        // B1: zurück zur automatischen Aufteilung, Inspektor wieder an.
                        g.settings.left_width = 0;
                        g.settings.right_width = 0;
                        g.settings.inspector_visible = true;
                        settings_sync_inspector_menu();
                    } else {
                        RECT client{}, status{};
                        GetClientRect(h, &client);
                        GetWindowRect(g.status, &status);
                        const int step = main_layout_scale(40, g.main_dpi);
                        const int split = g.main_layout.splitter.y +
                            (id == ID_MENU_MAPS_MORE ? -step : step); // Kartenbaum unten wie XP
                        g.wanted_map_height = main_map_height_for_split(
                            static_cast<int>(client.right), static_cast<int>(client.bottom),
                            toolbar_height(), static_cast<int>(status.bottom - status.top), split, g.main_dpi);
                    }
                    layout_children(false);
                    main_panel_reveal(g.palette, GetFocus());
                    main_panel_reveal(g.inspector, GetFocus());
                    return 0;
                }
                case ID_MENU_MAPPROPS:
                    open_map_props();
                    return 0;
                case IDC_MAP_PROPS_BUTTON: {
                    const int selected = maptree_selected();
                    if (selected >= 0) maptree_queue_action(MapTreeActionKind::Properties, selected);
                    return 0;
                }
                case IDC_MAP_NEW_BUTTON:
                    maptree_queue_action(MapTreeActionKind::New, maptree_selected());
                    return 0;
                case ID_MENU_MAPNEW:
                    open_map_new();
                    return 0;
                case ID_MENU_MAPDEL:
                    delete_current_map();
                    return 0;
                case IDC_BTN_INSP_PLACEMENT:
                case IDC_BTN_INSP_EVENTS:
                    // Gleicher Weg wie Menü/Tastenkürzel: per WM_COMMAND posten.
                    PostMessageW(g.main, WM_COMMAND, static_cast<WPARAM>(
                        inspector_button_command(id == IDC_BTN_INSP_EVENTS
                            ? InspectorButton::Events : InspectorButton::Placement,
                            ID_MENU_PLACEMENT, ID_MENU_EVENTS)), 0);
                    return 0;
                case ID_MENU_EVENTS:
                    open_event_editor();
                    return 0;
                case ID_MENU_PLACEMENT:
                    open_placement_dialog();
                    return 0;
                case ID_MENU_SCRIPTS:
                    open_script_editor();
                    return 0;
                case ID_MENU_IMPORT_TEX:
                    open_import_texture();
                    return 0;
                case ID_MENU_MATERIALS:
                    open_material_dialog();
                    return 0;
                case ID_MENU_DATABASE:
                    open_database_dialog();
                    return 0;
                case ID_MENU_SOUNDTEST:
                    open_soundtest_dialog();
                    return 0;
                case ID_MENU_PLAYTEST:
                    start_playtest();
                    return 0;
                case ID_MENU_PLAYTEST_OPTIONS:
                    open_playtest_options();
                    return 0;
                case ID_MENU_PROJECT:
                    open_project_dialog();
                    return 0;
                case ID_MENU_TILESET:
                    open_tileset_dialog();
                    return 0;
                case IDC_BTN_ERROR:
                    // Etappe 38: kleiner Indicator neben dem Windows-Schließen;
                    // er öffnet genau den vorhandenen F10-Problemedialog.
                    open_problems_dialog();
                    return 0;
                case ID_MENU_PROBLEMS:
                    open_problems_dialog();
                    return 0;
                case ID_MENU_LOG:
                    open_log_dialog();
                    return 0;
                case ID_MENU_HELP:
                    // B9: zwei Reiter (Bedienung / Tastenkürzel) statt einer
                    // MessageBox - der Text ist scrollbar, die Kürzel suchbar.
                    open_help_dialog(0);
                    return 0;
                case ID_MENU_SHORTCUTS:
                    open_help_dialog(1);
                    return 0;
                case ID_MENU_UNDO_HISTORY:
                    open_undo_history_dialog();
                    return 0;
                case ID_MENU_COLORS:
                    open_colors_dialog();
                    return 0;
                case ID_MENU_FIRST_RUN:
                    open_first_run_dialog();
                    return 0;
                case ID_MENU_HELP_CONTEXT:
                    // B9: ohne Auswahl das Fenster, das vorne ist - sonst Überblick.
                    {
                        const int index = help_context_for_window(GetForegroundWindow());
                        open_help_context(index >= 0 ? index : 0);
                    }
                    return 0;
                case IDC_PREFAB_LIST:
                    if (code == LBN_SELCHANGE) {
                        g.sel_prefab = static_cast<int>(SendMessageW(g.list_prefab, LB_GETCURSEL, 0, 0));
                        set_mode(1);
                        status_mode((L"Setzen: " + utf8_to_wide(
                            g.sel_prefab >= 0 && g.sel_prefab < static_cast<int>(g.prefabs.size())
                                ? g.prefabs[static_cast<size_t>(g.sel_prefab)].name : std::string("?"))).c_str());
                    }
                    return 0;
                case ID_CTX_PLACE:
                    if (g.hover_valid) {
                        set_mode(1);
                        place_object(g.hover_pos.x, g.hover_pos.z);
                        update_title();
                    }
                    return 0;
                case ID_CTX_FOCUS:
                    if (object_viewable(g.sel_obj)) {
                        cancel_object_drag();
                        const float ox = obj_number(g.sel_obj, "x", 0);
                        const float oz = obj_number(g.sel_obj, "z", 0);
                        focus_camera_point(ox, oz, base_y_at(ox, oz) + obj_number(g.sel_obj, "y", 0));
                        status_mode(g.cam_top_down ? L"Objekt in der Draufsicht zentriert"
                                                   : L"Kamera auf Objekt gerichtet");
                    }
                    return 0;
                case ID_CTX_DUP:
                    duplicate_selected();
                    sync_object_list();
                    update_title();
                    return 0;
                case ID_CTX_DROP_TERRAIN:
                    drop_selected_to_terrain();
                    return 0;
                case ID_CTX_DEL:
                    delete_selected();
                    sync_object_list();
                    update_title();
                    return 0;
                case IDC_BTN_PLACE:
                    set_mode(1);
                    status_mode(L"Setzen: Vorschau folgt dem Cursor, Klick setzt | R = drehen");
                    return 0;
                case IDC_BTN_SELECT:
                    set_mode(2);
                    status_mode(L"Auswahl: Bereich aufziehen markiert Objekte und Events; Entf löscht, Strg+D dupliziert Objekte");
                    return 0;
                case IDC_BTN_MOVE:
                    set_mode(3);
                    status_mode(L"Verschieben: Objekt ziehen (Linksklick halten)");
                    return 0;
                case IDC_BTN_PAINT: {
                    // Etappe 18e: Boden-Malwerkzeug. Pinseltextur = aktuelle
                    // Tileset-Auswahl (oder Default weg), Grösse per +/- im
                    // Mal-Modus, Shift+Klick radiert.
                    set_mode(4);
                    if (g_ts.win && !g_ts.sel.empty()) g.paint_tex = g_ts.sel;
                    status_mode((L"Boden malen: " + utf8_to_wide(g.paint_tex) +
                                 L" | +/- Grösse | Shift = Radierer").c_str());
                    core::log_info("Malwerkzeug aktiviert (Textur '" + g.paint_tex +
                                   "', Grösse " + std::to_string(g.paint_size) + " m)");
                    return 0;
                }
                case IDC_BTN_HEIGHT: {
                    // Etappe 18l: Höhen-Malwerkzeug. Berge/Senken direkt an
                    // der angeklickten Stelle, Default-Karten sind flach
                    // (Amplitude 0) - Erhöhen/Lesen ohne Seed-Fummelei.
                    set_mode(5);
                    status_mode((L"Höhe malen: +" + std::to_wstring(static_cast<int>(height_step())) +
                                 L" m pro Klick | +/- Grösse | Shift = Senke").c_str());
                    core::log_info("H\xC3\xB6hen-Malwerkzeug aktiviert (Schritt " +
                                   std::to_string(height_step()) + " m, Grösse " +
                                   std::to_string(g.paint_size) + " m)");
                    return 0;
                }
                case IDC_BTN_SHAPE_PEN:
                case IDC_BTN_SHAPE_RECT:
                case IDC_BTN_SHAPE_ELLIPSE:
                case IDC_BTN_SHAPE_FILL: {
                    // B2: Form wählen. Außerhalb der Malmodi wechselt der Klick
                    // auf Boden malen - wie XP, wo das Werkzeug auf die aktive
                    // Ebene wirkt und nicht ins Leere zeigt.
                    const int wahl = id - IDC_BTN_SHAPE_PEN;
                    g.brush_shape = static_cast<BrushShape>(wahl);
                    if (!g.paint_mode && !g.height_mode)
                        SendMessageW(h, WM_COMMAND, IDC_BTN_PAINT, 0);
                    // Füllen ist ein Bodenwerkzeug: Im Höhenmodus würde ein
                    // Klick sonst still nichts tun.
                    if (brush_shape_is_fill(g.brush_shape) && g.height_mode)
                        SendMessageW(h, WM_COMMAND, IDC_BTN_PAINT, 0);
                    toolbar_sync_shape();
                    const std::wstring form = utf8_to_wide(brush_shape_name(g.brush_shape));
                    status_mode((L"Zeichnen: " + form +
                                 (brush_shape_is_fill(g.brush_shape)
                                      ? L" | Klick füllt die ganze Bodenschicht (ein Undo-Schritt)"
                                      : brush_shape_is_area(g.brush_shape)
                                          ? L" | Maus ziehen spannt die Form auf, Loslassen füllt"
                                          : L" | freier Strich")).c_str());
                    settings_save();
                    return 0;
                }
                case IDC_BTN_UNDO:
                    undo_action();
                    return 0;
                case IDC_BTN_REDO:
                    redo_action();
                    return 0;
                case IDC_BTN_ROTATE:
                    rotate_selected(math::PI / 6.0f);
                    return 0;
                case IDC_BTN_DELETE:
                    delete_selected();
                    update_title();
                    return 0;
                case IDC_BTN_DUPLICATE:
                    duplicate_selected();
                    update_title();
                    return 0;
                case IDC_BTN_APPLY:
                    if (apply_property_fields()) update_title();
                    return 0;
                default:
                    if (id >= ID_MENU_MAP_BASE &&
                        id < ID_MENU_MAP_BASE + static_cast<int>(g.map_files.size())) {
                        if (id - ID_MENU_MAP_BASE == g.cur_map) return 0;
                        if (load_map(id - ID_MENU_MAP_BASE)) {
                            sync_object_list();
                            sync_property_fields();
                            update_title();
                            status_mode(L"Karte geladen");
                        }
                    }
                    return 0;
            }
        }

        case WM_CLOSE:
            // Etappe 49: ein laufender Playtest wird beim Schließen beendet,
            // damit kein Spielprozess ohne betreuenden Editor zurückbleibt.
            if (playtest_running()) playtest_stop();
            if (g.props_dlg) {
                SetForegroundWindow(g.props_dlg);
                return 0;   // erst den offenen Dialog bestätigen oder abbrechen
            }
            cancel_object_drag();
            if (!resolve_event_editor() || !resolve_object_edits()) return 0;
            if (g.dirty) {
                const int r = data_prompt(h, L"Ungespeicherte Änderungen verwerfen?",
                                          L"RuneEditor", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2);
                if (r != IDYES) return 0;
            }
            if (database_editor_open() && !database_request_close()) return 0;
            if (!script_request_close()) return 0;
            DestroyWindow(h);
            return 0;

        // Etappe 18k: Kartenbaum - Auswahl laden, Doppelklick = Eigenschaften,
        // Umbenennen per Inplace-Edit (TVS_EDITLABELS).
        case WM_NOTIFY: {
            const NMHDR* nm = reinterpret_cast<const NMHDR*>(lp);
            if (!nm) break;
            if (g_toolbar && nm->code == TTN_GETDISPINFOW && nm->hwndFrom == reinterpret_cast<HWND>(
                    SendMessageW(g_toolbar, TB_GETTOOLTIPS, 0, 0))) {
                auto* tip = reinterpret_cast<NMTTDISPINFOW*>(lp);
                for (const ToolbarItem& item : TOOLBAR_ITEMS) {
                    if (item.command && static_cast<UINT_PTR>(item.command) == nm->idFrom) {
                        tip->lpszText = const_cast<LPWSTR>(item.tip);
                        return 0;
                    }
                }
            }
            // Etappe 19c: Objektliste (ListView) - Auswahl, Sortierung,
            // Doppelklick (Kamera) und Rechtsklick (Kontextmenü).
            if (nm->idFrom == IDC_OBJ_LIST && nm->hwndFrom) {
                if (nm->code == LVN_ITEMCHANGED) {
                    if (g.syncing_object_list) return 0;
                    const NMLISTVIEW* lv = reinterpret_cast<const NMLISTVIEW*>(lp);
                    if (((lv->uNewState ^ lv->uOldState) & LVIS_SELECTED) && !g.object_selection_queued) {
                        g.object_selection_queued = PostMessageW(h, WM_RECONCILE_OBJECT_SELECTION, 0, 0) != 0;
                    }
                    return 0;
                }
                if (nm->code == LVN_COLUMNCLICK) {
                    const NMLISTVIEW* lv = reinterpret_cast<const NMLISTVIEW*>(lp);
                    PostMessageW(h, WM_OBJECT_LIST_SORT, static_cast<WPARAM>(lv->iSubItem), 0);
                    return 0;
                }
                if (nm->code == NM_DBLCLK) {
                    // Nach dem Auswahlabgleich fokussieren, nicht versehentlich
                    // das vorherige Objekt, falls die Rückfrage abgebrochen wird.
                    const int selected = object_list_selected();
                    if (selected >= 0) PostMessageW(h, WM_OBJECT_LIST_FOCUS, static_cast<WPARAM>(selected + 1), 0);
                    return 0;
                }
                if (nm->code == NM_RCLICK) {
                    POINT pt{};
                    GetCursorPos(&pt);
                    PostMessageW(h, WM_OBJECT_LIST_CONTEXT, static_cast<WPARAM>(object_list_selected() + 1),
                                 MAKELPARAM(pt.x, pt.y));
                    return 0;
                }
                return 0;
            }
            // Etappe 38: Event-/NPC-Liste. Ein Klick richtet die Kamera aus,
            // ein Doppelklick öffnet F5 (NPC) bzw. F6 (Event).
            if (nm->idFrom == IDC_MARKER_LIST && nm->hwndFrom) {
                if (nm->code == LVN_ITEMCHANGED) {
                    if (g.syncing_marker_list || g.props_dlg) return 0;
                    EventNpcKind kind;
                    std::size_t index = 0;
                    if (marker_list_selected(kind, index))
                        PostMessageW(h, WM_MARKER_LIST_FOCUS,
                                     static_cast<WPARAM>(event_npc_lparam(kind, index)), 0);
                    return 0;
                }
                if (nm->code == NM_DBLCLK) {
                    if (g.props_dlg) return 0;
                    EventNpcKind kind;
                    std::size_t index = 0;
                    if (marker_list_selected(kind, index))
                        PostMessageW(h, WM_MARKER_LIST_OPEN,
                                     static_cast<WPARAM>(event_npc_lparam(kind, index)), 0);
                    return 0;
                }
                return 0;
            }
            if (nm->idFrom != IDC_MAPTREE || !nm->hwndFrom) break;
            switch (nm->code) {
                case TVN_SELCHANGING: {
                    // Der Dialog ist moduslos. Maus/Tastatur dürfen nicht zu
                    // einer anderen Karte wechseln, bevor er geschlossen ist.
                    // Programmgesteuerte Auswahl (z.B. maptree_fill) bleibt ok.
                    const NMTREEVIEWW* tv = reinterpret_cast<const NMTREEVIEWW*>(lp);
                    if (g.props_dlg && (tv->action == TVC_BYMOUSE ||
                                        tv->action == TVC_BYKEYBOARD)) return TRUE;
                    return FALSE;
                }
                case NM_CLICK:
                case NM_RCLICK: {
                    // B3: Mehrfachauswahl. Der TreeView markiert selbst nur eine
                    // Zeile; Strg schaltet um, Shift nimmt den Bereich ab dem
                    // Anker. Die Rechnung ist portabel in map_tree_rows.h.
                    POINT pt{};
                    GetCursorPos(&pt);
                    ScreenToClient(g.map_tree, &pt);
                    TVHITTESTINFO hit{};
                    hit.pt = pt;
                    TreeView_HitTest(g.map_tree, &hit);
                    const int row = hit.hItem ? maptree_row_at(hit.hItem) : -1;
                    const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                    const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                    if (nm->code == NM_CLICK || row < 0 || !g.map_doc.sel.has(row))
                        g.map_doc.click(row, ctrl, shift);
                    maptree_apply_selection();
                    maptree_update_buttons();
                    if (nm->code == NM_CLICK) return 0;
                    break;   // NM_RCLICK läuft weiter in den Kontextmenü-Weg
                }
                case TVN_SELCHANGED: {
                    const NMTREEVIEWW* tv = reinterpret_cast<const NMTREEVIEWW*>(lp);
                    maptree_update_buttons();
                    if ((tv->action == TVC_BYMOUSE || tv->action == TVC_BYKEYBOARD) &&
                        !g.map_selection_queued) {
                        g.map_selection_queued = PostMessageW(h, WM_RECONCILE_MAP_SELECTION, 0, 0) != 0;
                    }
                    return 0;
                }
                case NM_DBLCLK: {
                    // Erst den Kartenwechsel abgleichen; nach Abbruch nicht
                    // versehentlich Eigenschaften der alten Karte öffnen.
                    const int selected = maptree_selected();
                    if (selected >= 0) maptree_queue_action(MapTreeActionKind::Properties, selected);
                    return 0;
                }
                case TVN_BEGINDRAG: {
                    // B3: Karte per Drag&Drop umhängen (Teilbaum wandert mit).
                    if (g.props_dlg) return 0;
                    const NMTREEVIEWW* tv = reinterpret_cast<const NMTREEVIEWW*>(lp);
                    TVITEMW it{};
                    it.mask = TVIF_PARAM;
                    it.hItem = tv->itemNew.hItem;
                    if (TreeView_GetItem(g.map_tree, &it) && it.lParam >= 0)
                        maptree_drag_drop(static_cast<int>(it.lParam));   // Zeilenindex
                    return 0;
                }
                case TVN_KEYDOWN: {
                    // Z8: Tab rückt ein, Shift+Tab aus (XP-Baum-Bedienung).
                    if (g.props_dlg) return 0;
                    const NMTVKEYDOWN* kd = reinterpret_cast<const NMTVKEYDOWN*>(lp);
                    // B3: Strg+A wählt alle Zeilen, Entf löscht die Auswahl.
                    if (kd->wVKey == 'A' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                        maptree_select_all();
                        return 1;
                    }
                    if (kd->wVKey == VK_DELETE) {
                        if (g.map_doc.selection_covered().size() > 1 ||
                            g.map_doc.row_is_group(maptree_selected_row()))
                            delete_map_selection();
                        else if (maptree_selected() >= 0) delete_current_map();
                        return 1;
                    }
                    if (kd->wVKey != VK_TAB) return 0;
                    maptree_indent((GetKeyState(VK_SHIFT) & 0x8000) ? -1 : 1);
                    return 1;
                }
                case TVN_ITEMEXPANDEDW: {
                    // B3: Ein aufgeklappter Ordner zeigt das offene Icon.
                    const NMTREEVIEWW* tv = reinterpret_cast<const NMTREEVIEWW*>(lp);
                    const int row = maptree_row_at(tv->itemNew.hItem);
                    if (row < 0 || !g.map_doc.row_is_group(row)) return 0;
                    const int start = g.map_doc.row_of_card(map_tree_start_index());
                    const int icon = g.map_doc.row_icon(row, start,
                                                        (tv->itemNew.state & TVIS_EXPANDED) != 0);
                    TVITEMW bild{};
                    bild.mask = TVIF_HANDLE | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
                    bild.hItem = tv->itemNew.hItem;
                    bild.iImage = icon;
                    bild.iSelectedImage = icon;
                    SendMessageW(g.map_tree, TVM_SETITEMW, 0, reinterpret_cast<LPARAM>(&bild));
                    return 0;
                }
                case TVN_BEGINLABELEDIT: {
                    if (g.props_dlg) return TRUE;
                    // Nur Karten (nicht die Wurzel) sind umbenennbar.
                    const NMTVDISPINFOW* di =
                        reinterpret_cast<const NMTVDISPINFOW*>(lp);
                    TVITEMEXW it{};
                    it.hItem = di->item.hItem;
                    it.mask = TVIF_PARAM;
                    TreeView_GetItem(g.map_tree, &it);
                    // Z8: Auch Elternkarten (mit Kindern) sind umbenennbar; nur
                    // Wurzel und fremde Karten nicht (der Name steht in der Karte).
                    // B3: Gruppen tragen ihren Namen im Projekt und sind immer
                    // umbenennbar.
                    const int row = static_cast<int>(it.lParam);
                    if (g.map_doc.row_is_group(row)) return FALSE;
                    if (g.map_doc.card_of_row(row) != g.cur_map) return TRUE;
                    return FALSE;
                }
                case TVN_ENDLABELEDIT: {
                    if (g.props_dlg) return FALSE;
                    const NMTVDISPINFOW* di =
                        reinterpret_cast<const NMTVDISPINFOW*>(lp);
                    if (di->item.pszText && di->item.pszText[0]) {
                        TVITEMEXW it{};
                        it.hItem = di->item.hItem;
                        it.mask = TVIF_PARAM;
                        TreeView_GetItem(g.map_tree, &it);
                        const int row = static_cast<int>(it.lParam);
                        const std::string neu_name = wide_to_utf8(di->item.pszText);
                        if (g.map_doc.row_is_group(row)) {
                            // Gruppe: Name steht im Projekt, nicht in einer Karte.
                            if (!g.map_doc.rename_group(row, neu_name)) return FALSE;
                            if (!map_tree_save()) return FALSE;
                            PostMessageW(g.main, WM_REBUILD_MAP_MENU, 0, 0);
                            return TRUE;
                        }
                        return maptree_apply_rename(g.map_doc.card_of_row(row), neu_name) ? TRUE : FALSE;
                    }
                    return FALSE;      // leer: Edit verwerfen
                }
                default: break;
            }
            break;
        }

        // Ein Rechtsklick wählt den tatsächlich getroffenen Kartenknoten.
        // Den Wechsel wie bei Linksklick erst nach der TreeView-Nachricht und
        // mit denselben Rückfragen abgleichen; bei Abbruch kein Menü auf der
        // alten Karte öffnen. Shift+F10 behält die Tastaturauswahl.
        case WM_CONTEXTMENU: {
            if (reinterpret_cast<HWND>(wp) != g.map_tree) break;
            if (g.props_dlg) { SetForegroundWindow(g.props_dlg); return 0; }
            const POINT screen{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            if (!(screen.x == -1 && screen.y == -1)) {
                bool changed = false;
                main_tree_select_at(g.map_tree, screen, changed);
            }
            maptree_queue_action(MapTreeActionKind::Context, maptree_selected(), lp);
            return 0;
        }
        case WM_TREE_ACTION: {
            g.map_action_queued = false;
            // Eine neue Auswahl kann zwischen PostMessage und Zustellung
            // eingetroffen sein. Der Auswahlabgleich stellt die Aktion erneut zu.
            if (g.map_selection_queued || g.map_selection_resolving) return 0;
            MapTreeAction action = std::move(g.map_action);
            g.map_action = {};
            if (g.props_dlg || !maptree_action_matches(action)) return 0;
            if (action.kind == MapTreeActionKind::Properties) {
                if (action.index >= 0) open_map_props();
                return 0;
            }
            if (action.kind == MapTreeActionKind::New) {
                open_map_new();
                return 0;
            }
            if (action.kind != MapTreeActionKind::Context) return 0;
            const int idx = action.index;
            const std::uint64_t map_epoch = g.map_epoch;
            POINT pt{ GET_X_LPARAM(action.position), GET_Y_LPARAM(action.position) };
            if (pt.x == -1 && pt.y == -1) {
                RECT rect{};
                GetWindowRect(g.map_tree, &rect);
                pt.x = rect.left + 16;
                pt.y = rect.top + 16;
            }
            // B3: Die Auswahl kann mehrere Zeilen umfassen; Gruppen sind keine
            // Karten. Die Zeile unter dem Cursor bestimmt die Einzelbefehle.
            const int zeile = maptree_selected_row();
            const bool ist_gruppe = g.map_doc.row_is_group(zeile);
            const int gewaehlt = static_cast<int>(g.map_doc.selection_roots().size());
            const bool mehrere = gewaehlt > 1;
            HMENU popup = CreatePopupMenu();
            AppendMenuW(popup, MF_STRING | (idx >= 0 && !mehrere ? MF_ENABLED : MF_GRAYED),
                        IDM_TREE_PROPS, L"Eigenschaften...\tF2");
            AppendMenuW(popup, MF_STRING | (zeile >= 0 && !mehrere ? MF_ENABLED : MF_GRAYED),
                        IDM_TREE_RENAME, L"Umbenennen");
            // Z8: Kartenbaum-Hierarchie wie XP (Einrücken unter die Karte darüber)
            const bool hat_tiefe = zeile >= 0;
            const bool kann_einruecken = hat_tiefe && zeile > 0 &&
                                         g.map_doc.row_depth(zeile) < MAP_TREE_MAX_DEPTH;
            const bool kann_ausruecken = hat_tiefe && g.map_doc.row_depth(zeile) > 0;
            AppendMenuW(popup, MF_STRING | (kann_einruecken ? MF_ENABLED : MF_GRAYED),
                        IDM_TREE_INDENT, mehrere ? L"Auswahl einrücken\tTab" : L"Einrücken\tTab");
            AppendMenuW(popup, MF_STRING | (kann_ausruecken ? MF_ENABLED : MF_GRAYED),
                        IDM_TREE_OUTDENT, mehrere ? L"Auswahl ausrücken\tShift+Tab" : L"Ausrücken\tShift+Tab");
            AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
            // B3: Startkarte festlegen (Häkchen markiert die aktuelle Startkarte).
            const bool ist_start = idx >= 0 && idx == map_tree_start_index();
            AppendMenuW(popup, MF_STRING | (idx >= 0 && !mehrere ? MF_ENABLED : MF_GRAYED) |
                                   (ist_start ? MF_CHECKED : MF_UNCHECKED),
                        IDM_TREE_SETSTART, L"Als Startkarte festlegen");
            AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(popup, MF_STRING, IDM_TREE_NEW, L"Neue Karte...");
            // B3: Unterkarte unter der markierten Karte (nur wenn Platz in der Tiefe).
            const bool kann_unterkarte = idx >= 0 && !mehrere &&
                                         g.map_doc.row_depth(zeile) < MAP_TREE_MAX_DEPTH;
            AppendMenuW(popup, MF_STRING | (kann_unterkarte ? MF_ENABLED : MF_GRAYED),
                        IDM_TREE_NEWCHILD, L"Neue Karte als Unterkarte...");
            // B3: Gruppen (Ordner) wie im Dateimanager - anlegen und auflösen.
            AppendMenuW(popup, MF_STRING, IDM_TREE_GROUP_NEW, L"Neue Gruppe...");
            AppendMenuW(popup, MF_STRING | (ist_gruppe && !mehrere ? MF_ENABLED : MF_GRAYED),
                        IDM_TREE_GROUP_DISSOLVE, L"Gruppe auflösen (Karten behalten)");
            // B3: Karten-Icon wählen. Die Startkarte behält ihren Stern.
            if (idx >= 0 && !mehrere && !ist_start) {
                HMENU icon_menu = CreatePopupMenu();
                const wchar_t* icon_namen[] = { L"Karte (Blatt)", L"Karte mit Unterkarten",
                                                L"Dungeon", L"Stadt", L"Weltkarte" };
                const std::vector<int>& wahl = map_tree_icon_choices();
                const int aktuell = g.map_doc.icon_of(map_file_id(g.map_files[static_cast<size_t>(idx)]));
                for (size_t i = 0; i < wahl.size(); ++i) {
                    AppendMenuW(icon_menu, MF_STRING | (wahl[i] == aktuell ? MF_CHECKED : MF_UNCHECKED),
                                static_cast<UINT_PTR>(IDM_TREE_ICON_BASE + i), icon_namen[i]);
                }
                AppendMenuW(icon_menu, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(icon_menu, MF_STRING | (aktuell < 0 ? MF_CHECKED : MF_UNCHECKED),
                            static_cast<UINT_PTR>(IDM_TREE_ICON_BASE + wahl.size()), L"Automatisch");
                AppendMenuW(popup, MF_POPUP, reinterpret_cast<UINT_PTR>(icon_menu), L"Symbol");
            }
            AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(popup, MF_STRING | (!g.map_doc.sel.empty() ? MF_ENABLED : MF_GRAYED),
                        IDM_TREE_SELECT_ALL, L"Alle auswählen\tStrg+A");
            // B3: Kopieren/Einfügen (Einfügen nur mit gefüllter Ablage).
            AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(popup, MF_STRING | (idx >= 0 && !mehrere ? MF_ENABLED : MF_GRAYED),
                        IDM_TREE_COPY, L"Karte kopieren");
            AppendMenuW(popup, MF_STRING | (!g.map_clipboard.empty() ? MF_ENABLED : MF_GRAYED),
                        IDM_TREE_PASTE, L"Karte einfügen");
            AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
            // Löschen nennt die Zahl der betroffenen Zeilen (Teilbäume zählen mit).
            const int betroffen = static_cast<int>(g.map_doc.selection_covered().size());
            std::wstring loeschen_text = L"Löschen";
            if (betroffen > 1)
                loeschen_text += L" (" + std::to_wstring(betroffen) + L" Zeilen)";
            AppendMenuW(popup, MF_STRING | (zeile >= 0 ? MF_ENABLED : MF_GRAYED),
                        IDM_TREE_DELETE, loeschen_text.c_str());
            const int cmd = TrackPopupMenu(popup, TPM_RIGHTBUTTON | TPM_RETURNCMD,
                                           pt.x, pt.y, 0, h, nullptr);
            DestroyMenu(popup);
            // TrackPopupMenu pumpt Nachrichten: Karte, Projekt und Auswahl
            // müssen auch nach dem Schließen noch dieselben sein.
            if (g.props_dlg || g.map_epoch != map_epoch || !maptree_action_matches(action)) return 0;
            switch (cmd) {
                case IDM_TREE_PROPS:  if (idx >= 0) open_map_props(); break;
                case IDM_TREE_RENAME:
                    if (zeile >= 0) {
                        HTREEITEM sel = TreeView_GetSelection(g.map_tree);
                        if (sel) TreeView_EditLabel(g.map_tree, sel);
                    }
                    break;
                case IDM_TREE_INDENT:   maptree_indent(1); break;
                case IDM_TREE_OUTDENT:  maptree_indent(-1); break;
                case IDM_TREE_SETSTART: if (idx >= 0) maptree_set_start(idx); break;
                case IDM_TREE_NEW:    open_map_new(); break;
                case IDM_TREE_NEWCHILD:
                    if (idx >= 0 && idx < static_cast<int>(g.map_files.size()))
                        open_map_new(g.map_files[static_cast<size_t>(idx)]);
                    break;
                case IDM_TREE_COPY:
                    if (idx >= 0 && idx < static_cast<int>(g.map_files.size())) {
                        g.map_clipboard = g.map_files[static_cast<size_t>(idx)];
                        status_mode((L"Karte kopiert: " + utf8_to_wide(g.map_names[static_cast<size_t>(idx)])).c_str());
                    }
                    break;
                case IDM_TREE_PASTE: maptree_paste(); break;
                case IDM_TREE_DELETE:
                    if (zeile < 0) break;
                    if (g.map_doc.selection_covered().size() > 1) delete_map_selection();
                    else if (ist_gruppe) delete_map_selection();
                    else if (idx >= 0) delete_current_map();
                    break;
                case IDM_TREE_SELECT_ALL: maptree_select_all(); break;
                case IDM_TREE_GROUP_NEW: maptree_new_group(zeile); break;
                case IDM_TREE_GROUP_DISSOLVE:
                    if (ist_gruppe && g.map_doc.dissolve_group(zeile)) {
                        maptree_sync_from_doc();
                        if (map_tree_save()) {
                            maptree_fill();
                            status_mode(L"Gruppe aufgelöst, Karten behalten");
                        }
                    }
                    break;
                default:
                    // B3: Karten-Icon aus dem Untermenü. Der letzte Eintrag
                    // ("Automatisch") entfernt den Wunsch wieder.
                    const int icon_basis = static_cast<int>(IDM_TREE_ICON_BASE);
                    if (cmd >= icon_basis &&
                        cmd <= icon_basis + static_cast<int>(map_tree_icon_choices().size())) {
                        const size_t wahl = static_cast<size_t>(cmd - icon_basis);
                        const std::vector<int>& icons = map_tree_icon_choices();
                        const int icon = wahl < icons.size() ? icons[wahl] : -1;
                        if (idx >= 0 && g.map_doc.set_icon(g.map_doc.row_of_card(idx), icon)) {
                            if (map_tree_save()) maptree_fill();
                        }
                    }
                    break;
            }
            return 0;
        }

        case WM_DESTROY:
            // Etappe 49: Playtest-Prozess und Sperrfenster sauber freigeben.
            if (playtest_running()) playtest_stop();
            cancel_splitter_drag();
            settings_save();   // B1/B9: Aufteilung und Fensterplatz merken
            PostQuitMessage(0);
            return 0;
        case WM_NCDESTROY:
            // Kinder und Toolbar sind jetzt zerstört und nutzen Schrift/Icons
            // nicht mehr. Die Dialogschrift g.font gehört weiterhin dem Editor.
            if (g.main_font) { DeleteObject(g.main_font); g.main_font = nullptr; }
            if (g.ctx_view) { DestroyMenu(g.ctx_view); g.ctx_view = nullptr; }
            if (g.ctx_event) { DestroyMenu(g.ctx_event); g.ctx_event = nullptr; }
            if (g.ctx_obj) { DestroyMenu(g.ctx_obj); g.ctx_obj = nullptr; }
            if (g_toolbar_images) { ImageList_Destroy(g_toolbar_images); g_toolbar_images = nullptr; }
            g_toolbar = nullptr;
            break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// ------------------------------------------------------------
//  Start: Fenster, Texturen-Boot (Ruby), Karte, Schleife
// ------------------------------------------------------------
// ------------------------------------------------------------
//  Karten-Verwaltung (Etappe 17b): Eigenschaften-Dialog, Neue Karte,
//  Karte löschen. Alle Änderungen landen direkt im Karten-JSON.
// ------------------------------------------------------------
enum {
    IDLG_OK          = 4100,
    IDLG_CANCEL      = 4101,
    IDLG_NAME        = 4102,
    IDLG_WIDTH       = 4103,
    IDLG_HEIGHT      = 4104,
    IDLG_BERGE       = 4105,
    IDLG_SEED        = 4106,
    IDLG_AMP         = 4107,
    IDLG_FOG         = 4108,
    IDLG_FOGFAR      = 4109,
    IDLG_FOGCOL      = 4110,
    IDLG_PANCOL      = 4111,
    IDLG_NOTE        = 4112,
    IDLG_WTYPE       = 4113,   // Etappe 17h: Wetter-Typ (Combobox)
    IDLG_WINT        = 4114,   // Etappe 17h: Wetter-Intensität
    IDLG_BLOCKED     = 4115,   // Etappe 19k.2: Block-Zonen (x,z,w,h pro Zeile)
    IDLG_ENC_STEPS   = 4116,   // Etappe 19m: mittlere Schrittzahl
    IDLG_ENC_TROOPS  = 4117,   // eine Truppen-ID pro Zeile
    IDLG_ENC_COMBO   = 4118,   // vorhandene Projekt-Truppen
    IDLG_ENC_ADD     = 4119,
    IDLG_ENC_RELOAD  = 4120,
    IDLG_ENC_STATUS  = 4121,
    IDLG_ENC_DB      = 4122,   // Datenbank auch bei offenem F2 öffnen
    IDLG_BLOCK_LABEL = 4123,
    // Etappe 21: Kartenmusik (XP-Mapinfo) - bgm/bgs mit Name, Lautstaerke, Pitch.
    IDLG_BGM_NAME    = 4124,
    IDLG_BGM_VOL     = 4125,
    IDLG_BGM_PITCH   = 4126,
    IDLG_BGS_NAME    = 4127,
    IDLG_BGS_VOL     = 4128,
    IDLG_BGS_PITCH   = 4129,
    IDLG_FOGCOL_PICK = 4130,   // Etappe 35: Farbwähler statt nur Hex-Eingabe
    IDLG_PANCOL_PICK = 4131,
    IDLG_TABS        = 4132,   // Etappe 36: Reiter
    IDLG_SKY_CLOUDS  = 4133,   // Etappe 36: Himmel & Licht
    IDLG_SKY_SHADOW  = 4134,
    IDLG_SKY_TIME_ON = 4135,
    IDLG_SKY_TIME    = 4136,
    IDLG_SKY_TONE_R  = 4137,
    IDLG_SKY_TONE_G  = 4138,
    IDLG_SKY_TONE_B  = 4139,
    IDLG_SKY_TONE_GRAY = 4140,
    IDLG_JUMP_ALLOWED = 4141,  // Etappe 39: manueller Spielersprung
};

static HWND g_dlg = nullptr;

struct EncounterDlgState {
    EncounterForm before;
    MapPropsForm props_before;
    std::vector<EncounterTroopChoice> choices;
    std::string project;
    std::string map_file;
    int map_index = -1;
    bool syncing = false;
    bool troops_touched = false;
    bool steps_touched = false;
};
static EncounterDlgState g_enc_dlg;

void encounter_refresh_choices();
void encounter_add_choice();

// Etappe 36: F2/Neue-Karte DPI-gerecht und mit Reitern. Alle Koordinaten in
// dlg_control sind 96-DPI-Einheiten und werden hier skaliert (vorher feste
// Pixel + feste 16-px-Schrift -> abgeschnittene Beschriftungen).
static unsigned g_dlg_dpi = 96;
static HFONT g_dlg_font = nullptr;
static unsigned g_dlg_font_dpi = 0;
static int g_dlg_page = -1;                          // -1 = auf allen Reitern
static std::vector<std::pair<HWND, int>> g_dlg_pages;
static HWND g_dlg_tabs = nullptr;

int dlg_s(int v) { return MulDiv(v, static_cast<int>(g_dlg_dpi), 96); }

// B5: Scroll-/Resize-Ausschnitt für F2 und "Neue Karte". Die Schrift bleibt die
// gecachte g_dlg_font (über Dialoge hinweg wiederverwendet) — der Ausschnitt
// erzeugt deshalb keine eigene und gibt sie auch nicht frei.
static EventViewState g_dlg_view;

// Vor dem Anlegen eines Dialogs: DPI des Hauptfensters übernehmen.
void dlg_begin(HWND owner) {
    g_dlg_dpi = main_layout_dpi(owner ? GetDpiForWindow(owner) : 96);
    if (!g_dlg_font || g_dlg_font_dpi != g_dlg_dpi) {
        if (HFONT f = event_view_make_font(g_dlg_dpi)) {
            if (g_dlg_font) DeleteObject(g_dlg_font);
            g_dlg_font = f;
            g_dlg_font_dpi = g_dlg_dpi;
        }
    }
    g_dlg_page = -1;
    g_dlg_pages.clear();
    g_dlg_tabs = nullptr;
    g_dlg_view = EventViewState{};
    g_dlg_view.dpi = g_dlg_dpi;
    g_dlg_view.fallback_font = g_dlg_font ? g_dlg_font : g.font;
}

// Fensterrahmen für eine Clientfläche in 96-DPI-Einheiten. Die Fläche ist
// zugleich die Inhaltsgröße des Ausschnitts; die Scrollleisten kosten Platz,
// den AdjustWindowRectEx nicht mitrechnet (sonst fehlen unten rechts die Knöpfe).
RECT dlg_frame(int client_w, int client_h, DWORD style, DWORD ex_style) {
    g_dlg_view.content_width = client_w;
    g_dlg_view.content_height = client_h;
    const int scroll_w = (style & WS_HSCROLL) ? GetSystemMetricsForDpi(SM_CXVSCROLL, g_dlg_dpi) : 0;
    const int scroll_h = (style & WS_VSCROLL) ? GetSystemMetricsForDpi(SM_CYHSCROLL, g_dlg_dpi) : 0;
    RECT frame{0, 0, dlg_s(client_w) + scroll_w, dlg_s(client_h) + scroll_h};
    if (!AdjustWindowRectExForDpi(&frame, style, FALSE, ex_style, g_dlg_dpi))
        AdjustWindowRectEx(&frame, style, FALSE, ex_style);
    return frame;
}

HWND dlg_control(const wchar_t* cls, const wchar_t* text, DWORD style,
                 int x, int y, int w, int h, int id) {
    if (id != 0 && std::wcscmp(cls, L"Static") != 0) style |= WS_TABSTOP;
    // B5: event_view_add merkt die 96-DPI-Position, damit Scrollen, Rand-Resize
    // und DPI-Wechsel alle Kinder mitnehmen. Die Reiter-Sichtbarkeit bleibt
    // unberührt (event_view_place setzt keine SWP_SHOW/HIDEWINDOW).
    HWND c = event_view_add(g_dlg_view, g_dlg, cls, text, style, x, y, w, h, id);
    if (c && g_dlg_page >= 0) g_dlg_pages.push_back({c, g_dlg_page});
    return c;
}

// Reiter umschalten: nur die Steuerelemente der Seite zeigen. Verborgene
// Felder behalten ihren Text (Entwurf bleibt beim Wechsel erhalten).
void dlg_show_page(int page) {
    for (const auto& [hwnd, p] : g_dlg_pages) ShowWindow(hwnd, p == page ? SW_SHOW : SW_HIDE);
    if (g_dlg_tabs && TabCtrl_GetCurSel(g_dlg_tabs) != page) TabCtrl_SetCurSel(g_dlg_tabs, page);
}

// Fehlerfokus: zuerst auf den Reiter des Feldes wechseln.
void dlg_focus_field(HWND dlg, int id) {
    const HWND field = GetDlgItem(dlg, id);
    for (const auto& [hwnd, p] : g_dlg_pages)
        if (hwnd == field) { dlg_show_page(p); break; }
    SetFocus(field);
}

void dlg_label(const wchar_t* text, int x, int y, int w) {
    dlg_control(L"Static", text, 0, x, y, w, 20, 0);
}

std::string dlg_text(int id) {
    wchar_t buf[512];
    GetDlgItemTextW(g_dlg, id, buf, 512);
    return wide_to_utf8(buf);
}

// Etappe 19k.2: Text eines Dialogfelds OHNE 512-Zeichen-Limit. Mehrzeiler
// (Kommentar, Block-Zonen) können länger sein - dlg_text würde dort still
// abschneiden und beim Speichern Zeilen verlieren.
std::string dlg_text_long(int id) {
    HWND h = GetDlgItem(g_dlg, id);
    if (!h) return std::string();
    const int len = GetWindowTextLengthW(h);
    if (len <= 0) return std::string();
    std::wstring buf(static_cast<size_t>(len) + 1, L'\0');
    GetWindowTextW(h, &buf[0], static_cast<int>(buf.size()));
    return wide_to_utf8(buf.c_str());
}

void dlg_set_text(int id, const std::string& s) {
    SetDlgItemTextW(g_dlg, id, utf8_to_wide(s).c_str());
}

// Alle angezeigten allgemeinen Werte als Vergleichsstand aufnehmen. So
// schreibt ein reines Encounter-Edit weder gerundete Terrain-Werte noch
// unberührte Block-Zonen oder unbekannte Eigenschaften zurück.
MapPropsForm dlg_map_props_form() {
    MapPropsForm form;
    form.name = dlg_text_long(IDLG_NAME);
    form.width = dlg_text_long(IDLG_WIDTH);
    form.height = dlg_text_long(IDLG_HEIGHT);
    form.seed = dlg_text_long(IDLG_SEED);
    form.amplitude = dlg_text_long(IDLG_AMP);
    form.mountains = IsDlgButtonChecked(g_dlg, IDLG_BERGE) == BST_CHECKED;
    form.jump_allowed = IsDlgButtonChecked(g_dlg, IDLG_JUMP_ALLOWED) == BST_CHECKED;
    form.fog_on = IsDlgButtonChecked(g_dlg, IDLG_FOG) == BST_CHECKED;
    form.fog_far = dlg_text_long(IDLG_FOGFAR);
    form.fog_color = dlg_text_long(IDLG_FOGCOL);
    form.panorama_color = dlg_text_long(IDLG_PANCOL);
    form.weather_type = static_cast<int>(SendMessageW(GetDlgItem(g_dlg, IDLG_WTYPE),
                                                       CB_GETCURSEL, 0, 0));
    form.weather_intensity = dlg_text_long(IDLG_WINT);
    form.note = dlg_text_long(IDLG_NOTE);
    form.blocked = dlg_text_long(IDLG_BLOCKED);
    // Etappe 21: Kartenmusik.
    form.bgm_name = dlg_text_long(IDLG_BGM_NAME);
    form.bgm_volume = dlg_text_long(IDLG_BGM_VOL);
    form.bgm_pitch = dlg_text_long(IDLG_BGM_PITCH);
    form.bgs_name = dlg_text_long(IDLG_BGS_NAME);
    form.bgs_volume = dlg_text_long(IDLG_BGS_VOL);
    form.bgs_pitch = dlg_text_long(IDLG_BGS_PITCH);
    // Etappe 36: Himmel & Licht (im Dialog „Neue Karte“ nicht vorhanden ->
    // leere Texte, dort ungenutzt).
    form.sky_clouds = dlg_text_long(IDLG_SKY_CLOUDS);
    form.sky_cloud_shadow = dlg_text_long(IDLG_SKY_SHADOW);
    form.sky_time_on = IsDlgButtonChecked(g_dlg, IDLG_SKY_TIME_ON) == BST_CHECKED;
    form.sky_time = dlg_text_long(IDLG_SKY_TIME);
    form.sky_tone_r = dlg_text_long(IDLG_SKY_TONE_R);
    form.sky_tone_g = dlg_text_long(IDLG_SKY_TONE_G);
    form.sky_tone_b = dlg_text_long(IDLG_SKY_TONE_B);
    form.sky_tone_gray = dlg_text_long(IDLG_SKY_TONE_GRAY);
    return form;
}

// Nur gespeicherte Projekt-Datenbank lesen; F9 kann als eigenes modusloses
// Fenster offen sein. Nicht gespeicherte F9-Änderungen gelten im Spiel nicht.
bool encounter_read_database(JsonValue& db, std::wstring& status) {
    std::string text;
    if (!read_file(g.project_dir + "\\database.json", text)) {
        status = L"Datenbank fehlt oder ist nicht lesbar.\r\nF9: anlegen und speichern.";
        return false;
    }
    try {
        db = json_parse(text);
    } catch (const std::exception&) {
        status = L"Datenbank: ungültiges JSON.\r\nDatei vor F9-Speichern prüfen.";
        return false;
    }
    const JsonValue* troops = db.is_obj() ? db.find("troops") : nullptr;
    if (!db.is_obj() || (troops && !troops->is_null() && !troops->is_arr())) {
        status = L"Ungültige Truppenliste.\r\nDatei vor F9-Speichern prüfen.";
        return false;
    }
    status.clear();
    return true;
}

void encounter_refresh_choices() {
    HWND combo = GetDlgItem(g_dlg, IDLG_ENC_COMBO);
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    g_enc_dlg.choices.clear();
    JsonValue db;
    std::wstring status;
    if (encounter_read_database(db, status)) {
        g_enc_dlg.choices = encounter_database_choices(db);
        status = g_enc_dlg.choices.empty()
            ? L"Keine Truppen: in F9 anlegen,\r\nspeichern und hier neu laden."
            : L"Nur gespeicherte F9-Truppen\r\nwerden hier angezeigt.";
        for (size_t i = 0; i < g_enc_dlg.choices.size(); ++i) {
            const EncounterTroopChoice& choice = g_enc_dlg.choices[i];
            std::wstring label = utf8_to_wide(choice.id);
            if (encounter_id_editable(choice.name) && choice.name != choice.id) {
                label += L" — " + utf8_to_wide(choice.name);
            }
            const LRESULT item = SendMessageW(combo, CB_ADDSTRING, 0,
                                              reinterpret_cast<LPARAM>(label.c_str()));
            if (item != CB_ERR && item != CB_ERRSPACE) {
                SendMessageW(combo, CB_SETITEMDATA, static_cast<WPARAM>(item),
                             static_cast<LPARAM>(i));
            }
        }
    }
    const LRESULT count = SendMessageW(combo, CB_GETCOUNT, 0, 0);
    if (count > 0) SendMessageW(combo, CB_SETCURSEL, 0, 0);
    EnableWindow(GetDlgItem(g_dlg, IDLG_ENC_ADD), count > 0 ? TRUE : FALSE);
    SetDlgItemTextW(g_dlg, IDLG_ENC_STATUS, status.c_str());
}

void encounter_add_choice() {
    HWND combo = GetDlgItem(g_dlg, IDLG_ENC_COMBO);
    const LRESULT selected = SendMessageW(combo, CB_GETCURSEL, 0, 0);
    if (selected == CB_ERR) return;
    const LRESULT index = SendMessageW(combo, CB_GETITEMDATA,
                                       static_cast<WPARAM>(selected), 0);
    if (index < 0 || static_cast<size_t>(index) >= g_enc_dlg.choices.size()) return;
    std::string lines = dlg_text_long(IDLG_ENC_TROOPS);
    if (!lines.empty() && lines.back() != '\r' && lines.back() != '\n') lines += "\r\n";
    else if (!lines.empty() && lines.back() == '\r') lines += '\n';
    lines += g_enc_dlg.choices[static_cast<size_t>(index)].id;
    dlg_set_text(IDLG_ENC_TROOPS, lines);
    g_enc_dlg.troops_touched = true;
    HWND edit = GetDlgItem(g_dlg, IDLG_ENC_TROOPS);
    const int len = GetWindowTextLengthW(edit);
    SendMessageW(edit, EM_SETSEL, len, len);
    SendMessageW(edit, EM_SCROLLCARET, 0, 0);
    SetFocus(edit);
}

LRESULT CALLBACK dlg_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (g.data_prompt_active) {
        // Ein Edit-Control kann eine bereits zugestellte Textänderung noch
        // melden. Die Berührungsmarke behalten, aber keine Aktion ausführen.
        if (msg == WM_COMMAND && g.dlg_mode == 1 && !g_enc_dlg.syncing && HIWORD(wp) == EN_CHANGE) {
            if (LOWORD(wp) == IDLG_ENC_TROOPS) g_enc_dlg.troops_touched = true;
            if (LOWORD(wp) == IDLG_ENC_STEPS) g_enc_dlg.steps_touched = true;
        }
        if (msg == WM_COMMAND || msg == WM_CLOSE) return 0;
    }
    // B5: Scrollleisten, Mausrad (Shift = waagerecht), Rand-Resize, DPI-Wechsel
    // und Mindestgröße — dasselbe Gerüst wie bei F6/F7/F9.
    if (h == g_dlg && event_view_message(g_dlg_view, h, msg, wp, lp)) return 0;
    switch (msg) {
        // Das Fenster nutzt eine eigene Klasse statt eines Dialog-Templates;
        // IsDialogMessage muss trotzdem den Standard-Button ermitteln können.
        case DM_GETDEFID:
            return MAKELRESULT(IDLG_OK, DC_HASDEFID);
        case WM_NOTIFY: {
            // Etappe 36: Reiterwechsel.
            const NMHDR* nm = reinterpret_cast<const NMHDR*>(lp);
            if (nm && nm->idFrom == IDLG_TABS && nm->code == TCN_SELCHANGE && g_dlg_tabs) {
                dlg_show_page(TabCtrl_GetCurSel(g_dlg_tabs));
                return 0;
            }
            break;
        }
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            const int code = HIWORD(wp);
            if (g.dlg_mode == 1 && !g_enc_dlg.syncing) {
                if (code == EN_CHANGE && id == IDLG_ENC_TROOPS) g_enc_dlg.troops_touched = true;
                if (code == EN_CHANGE && id == IDLG_ENC_STEPS) g_enc_dlg.steps_touched = true;
                if (code == BN_CLICKED && id == IDLG_ENC_ADD) { encounter_add_choice(); return 0; }
                if (code == BN_CLICKED && id == IDLG_ENC_RELOAD) { encounter_refresh_choices(); return 0; }
                if (code == BN_CLICKED && id == IDLG_ENC_DB) { open_database_dialog(); return 0; }
            }
            // Etappe 35: Windows-Farbwähler für Nebel-/Himmelfarbe. Schreibt nur
            // den Hex-Text ins Feld; Prüfung und Übernahme laufen wie bisher über OK.
            if (code == BN_CLICKED && (id == IDLG_FOGCOL_PICK || id == IDLG_PANCOL_PICK)) {
                const int field = id == IDLG_FOGCOL_PICK ? IDLG_FOGCOL : IDLG_PANCOL;
                const std::string text = dlg_text(field);
                std::uint32_t rgb = parse_hex_color(text);
                if (rgb == 0 && text != "000000" && text != "0x000000")
                    rgb = id == IDLG_FOGCOL_PICK ? 0xBFD8EC : 0x3D6FB5;
                static COLORREF custom[16] = {};
                CHOOSECOLORW cc{};
                cc.lStructSize = sizeof(cc);
                cc.hwndOwner = h;
                cc.rgbResult = RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
                cc.lpCustColors = custom;
                cc.Flags = CC_RGBINIT | CC_FULLOPEN;
                if (ChooseColorW(&cc)) {
                    wchar_t buf[16];
                    swprintf(buf, 16, L"%02X%02X%02X", GetRValue(cc.rgbResult),
                             GetGValue(cc.rgbResult), GetBValue(cc.rgbResult));
                    SetDlgItemTextW(h, field, buf);
                }
                return 0;
            }
            if (id == IDLG_OK || id == IDOK) {
                if (g.dlg_mode == 1 && !apply_props_from_dlg()) return 0;
                if (g.dlg_mode == 2 && !apply_new_from_dlg()) return 0;
                DestroyWindow(h);
                return 0;
            }
            if (id == IDLG_CANCEL || id == IDCANCEL) {
                DestroyWindow(h);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            if (g.props_dlg == h) {
                g.props_dlg = nullptr;
                g.dlg_mode = 0;
                if (g.map_tree) EnableWindow(g.map_tree, TRUE);
                maptree_update_buttons();
            }
            if (g_dlg == h) {
                g_dlg = nullptr;
                g_dlg_view.ready = false;
                g_dlg_view.controls.clear();
            }
            return 0;
        case WM_NCDESTROY:
            // Die Schrift ist gecacht (g_dlg_font) und gehört nicht dem
            // Ausschnitt; event_view_dispose löscht nur seine eigene.
            if (GetDlgCtrlID(h) == 0) event_view_dispose(g_dlg_view);
            break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void modal_loop(HWND dlg) {
    EnableWindow(g.main, FALSE);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_QUIT) break;
        // B9: Diese Schleife ersetzt die Hauptschleife - die F-Tasten-Abfrage
        // dort läuft nicht. F1 gehört trotzdem zur Hilfe des Dialogs.
        if (help_context_handle_f1(msg)) continue;
        if (IsDialogMessageW(dlg, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
        if (!IsWindow(dlg)) break;
    }
    EnableWindow(g.main, TRUE);
    SetForegroundWindow(g.main);
}

// Etappe 18e: Boden-Fläche anlegen (rev = false) oder Punkt-löschen (true).
// Zentriert x/z, Ausdehnung w/h; legt terrain.splats an, falls fehlt.
// Rückgabe: true wenn die Karte geändert wurde.
bool splat_edit(float cx, float cz, float sw, float sh,
               const std::string& tex, bool erase, bool snap) {
    if (g.cur_map < 0) return false;
    if (snap) {   // aufs Raster ziehen (wie Objekte)
        cx = std::round(cx / g.grid) * g.grid;
        cz = std::round(cz / g.grid) * g.grid;
        sw = std::max(g.grid, std::round(sw / g.grid) * g.grid);
        sh = std::max(g.grid, std::round(sh / g.grid) * g.grid);
    }
    if (erase && !g.map_root.find("terrain")) return false;
    if (!erase) {
        TerrainPreview candidate = terrain_preview_read(g.map_root);
        if (!candidate.ok()) return false;
        candidate.splats.push_back(world::SplatRect{cx - sw * 0.5f, cz - sh * 0.5f, sw, sh, tex});
        if (world::terrain_check_splats(candidate.plan, candidate.splats) != world::TerrainProblem::None) {
            MessageBoxW(g.main, L"Diese Fläche würde das Terrain-Budget überschreiten.",
                        L"Terrain", MB_OK | MB_ICONWARNING); return false;
        }
    }
    JsonValue* ter = writable_terrain();
    if (!ter || !preview_unique(*ter, "splats")) return false;
    JsonValue* arr = ter->find("splats");
    if (erase && (!arr || !arr->is_arr())) return false;
    if (arr && !arr->is_arr()) {
        MessageBoxW(g.main, L"terrain.splats ist keine Liste; die Altdaten bleiben erhalten.",
                    L"Terrain", MB_OK | MB_ICONWARNING);
        return false;
    }
    if (!arr) arr = &ter->set("splats", JsonValue::make_arr());

    if (!erase) {
        JsonValue e = JsonValue::make_obj();
        e.set("tex", JsonValue::make_str(tex));
        e.set("x", JsonValue::make_num(static_cast<double>(cx - sw * 0.5f)));
        e.set("z", JsonValue::make_num(static_cast<double>(cz - sh * 0.5f)));
        e.set("w", JsonValue::make_num(static_cast<double>(sw)));
        e.set("h", JsonValue::make_num(static_cast<double>(sh)));
        arr->arr.push_back(e);
        return true;
    }
    // Ein Radierer darf bei extrem langen Listen keine unbegrenzte Suche
    // auslösen; einzelne sichtbare Einträge können stattdessen in F7 weg.
    if (arr->arr.size() > world::TERRAIN_MAX_SPLATS) {
        MessageBoxW(g.main, L"Zu viele Bodenflächen für den Radierer. Bitte die Liste in F7 prüfen.",
                    L"Terrain", MB_OK | MB_ICONWARNING);
        return false;
    }
    // Letzte (späteste) gültige Fläche unter dem Punkt entfernen.
    for (std::size_t i = arr->arr.size(); i-- > 0;) {
        const JsonValue& e = arr->arr[i];
        if (!e.is_obj()) continue;
        world::SplatRect s;
        if (!preview_splat(e, s)) continue;
        if (cx >= s.x && cx < s.x + s.w && cz >= s.z && cz < s.z + s.h) {
            arr->arr.erase(arr->arr.begin() + static_cast<std::ptrdiff_t>(i));
            return true; // eine vorhandene leere Liste bleibt erhalten
        }
    }
    return false;
}

// Etappe 18l: Höhen-Schritt pro Klick (Meter). Ein Klick Klick stapelt.
float height_step() { return 2.0f; }

// Etappe 18l: Berg/Senke an (cx,cz) malen. Legt terrain.heights an, hängt
// einen weichen Pinsel {x,z,r,h} an (r = halbe Pinselgrösse, h = +-Schritt).
// Rückgabe: Anzahl Pinsel-Einträge nach dem Malen (0 = kein Kartenkontext).
int height_edit(float cx, float cz, bool sink, bool snap) {
    if (g.cur_map < 0) return 0;
    // aufs Raster ziehen wie Objekte/Splats, Radius mind. 1 Rasterzelle
    if (snap) {
        cx = std::round(cx / g.grid) * g.grid;
        cz = std::round(cz / g.grid) * g.grid;
    }
    const float r = std::max(g.grid, g.paint_size * 0.5f);
    const float hgt = sink ? -height_step() : height_step();
    TerrainPreview candidate = terrain_preview_read(g.map_root);
    if (!candidate.ok()) return 0;
    auto within_budget = [&candidate]() {
        if (world::terrain_check_brushes(candidate.plan, candidate.brushes) == world::TerrainProblem::None)
            return true;
        MessageBoxW(g.main, L"Dieser Höhenpinsel würde den sicheren Bereich oder das Rechenbudget überschreiten.",
                    L"Terrain", MB_OK | MB_ICONWARNING);
        return false;
    };

    // Vor dem erstmaligen Anlegen von terrain/heights prüfen, damit ein
    // abgelehnter Pinsel auch keine leeren Felder in der Karte hinterlässt.
    const JsonValue* old_terrain = g.map_root.find("terrain");
    const JsonValue* old_heights = old_terrain && old_terrain->is_obj() ? old_terrain->find("heights") : nullptr;
    if (!old_heights) {
        candidate.brushes.push_back(math::Vec4{cx, hgt, cz, r});
        if (!within_budget()) return 0;
    }
    JsonValue* ter = writable_terrain();
    if (!ter || !preview_unique(*ter, "heights")) return 0;
    JsonValue* arr = ter->find("heights");
    if (arr && !arr->is_arr()) {
        MessageBoxW(g.main, L"terrain.heights ist keine Liste; die Altdaten bleiben erhalten.",
                    L"Terrain", MB_OK | MB_ICONWARNING);
        return 0;
    }
    if (!arr) arr = &ter->set("heights", JsonValue::make_arr());

    // Aufeinanderfolgende Klicks an derselben Stelle (gleiche Kachel) zum
    // selben Pinsel addieren, damit die JSON-Liste beim "Höhen-Stapeln"
    // nicht endlos wächst.
    const double cell = static_cast<double>(g.grid);
    for (size_t i = 0; i < arr->arr.size(); ++i) {
        JsonValue& e = arr->arr[i];
        if (!e.is_obj()) continue;
        const JsonValue* ex = e.find("x");
        const JsonValue* ez = e.find("z");
        const JsonValue* er = e.find("r");
        if (!ex || !ez || !er) continue;
        const double dx = ex->number(0) - static_cast<double>(cx);
        const double dz = ez->number(0) - static_cast<double>(cz);
        const double rr = er->number(0);
        if (dx * dx + dz * dz <= cell * cell * 0.25 && rr == static_cast<double>(r)) {
            const JsonValue* eh = e.find("h");
            const double next = (eh ? eh->number(0) : 0.0) + static_cast<double>(hgt);
            if (!world::terrain_valid_brush(cx, cz, r, next)) return 0;
            candidate.brushes[i].y = static_cast<float>(next);
            if (!within_budget()) return 0;
            e.set("h", JsonValue::make_num(next));
            return static_cast<int>(arr->arr.size());
        }
    }

    // Bei einem bereits vorhandenen Array ist der neue Pinsel noch nicht in
    // candidate enthalten; das neu angelegte Array wurde oben schon geprüft.
    if (candidate.brushes.size() == arr->arr.size()) {
        candidate.brushes.push_back(math::Vec4{cx, hgt, cz, r});
        if (!within_budget()) return 0;
    }
    JsonValue e = JsonValue::make_obj();
    e.set("x", JsonValue::make_num(static_cast<double>(cx)));
    e.set("z", JsonValue::make_num(static_cast<double>(cz)));
    e.set("r", JsonValue::make_num(static_cast<double>(r)));
    e.set("h", JsonValue::make_num(static_cast<double>(hgt)));
    arr->arr.push_back(e);
    return static_cast<int>(arr->arr.size());
}

void regen_terrain() {
    if (!g.terrain || !g.renderer) return;
    g.terrain_error.clear();
    g.terrain_warning.clear();
    g.terrain_memory_error = false;
    g.terrain_field_warning = false;
    auto fail = [](const std::string& reason) {
        g.terrain->clear();
        g.renderer->clear_terrain();
        g.terrain_error = reason;
        core::log_warn("Terrain: " + reason + "; keine Vorschau, Kartendaten unverändert");
        status_mode(L"Keine Gelände-Vorschau — F10 zeigt die Ursache");
    };
    try {
        const TerrainPreview preview = terrain_preview_read(g.map_root);
        if (!preview.ok()) { fail(preview.error); return; }
        g.terrain_field_warning = !preview.warnings.empty();
        for (const std::string& warning : preview.warnings) core::log_warn("Terrain: " + warning);
        if (!g.terrain->set_height_brushes(preview.brushes)) {
            fail("Höhenpinsel konnten nicht übernommen werden"); return;
        }
        const world::TerrainPlan& p = preview.plan;
        if (!preview.splats.empty()) {
            const world::AtlasInfo atlas = g.renderer->update_atlas();
            if (world::atlas_has_texture(atlas, preview.texture)) {
                if (std::any_of(preview.splats.begin(), preview.splats.end(),
                    [&atlas](const world::SplatRect& s) { return !world::atlas_has_texture(atlas, s.tex); })) {
                    g.terrain_warning = "Bodenflächen-Textur fehlt im Atlas; betroffene Flächen zeigen die Basis";
                    core::log_warn("Splat-Boden: " + g.terrain_warning);
                }
                if (!g.terrain->generate_splat(p.width, p.height, p.res_x, p.seed, p.amplitude,
                                               preview.texture, preview.splats, atlas, preview.blend) ||
                    !g.renderer->set_terrain(g.terrain->vertices(), g.terrain->indices())) {
                    fail("Splat-Gelände konnte nicht aufgebaut werden"); return;
                }
                g.renderer->set_terrain_tex(atlas.tex_index);
                g.renderer->set_terrain_tile(world::ATLAS_NEUTRAL_TILE);
                core::log_info("Splat-Boden aktiv: " + std::to_string(preview.splats.size()) +
                               " Fläche(n), Atlas-Slot " + std::to_string(atlas.tex_index));
                return;
            }
            g.terrain_warning = atlas.valid
                ? "Basistextur fehlt im Atlas; Bodenflächen fehlen in der Einzeltextur-Vorschau"
                : "Kein Atlas möglich; Bodenflächen fehlen in der Einzeltextur-Vorschau";
            core::log_warn("Splat-Boden: " + g.terrain_warning);
        }
        if (!g.terrain->generate(p.width, p.height, p.res_x, p.seed, p.amplitude) ||
            !g.renderer->set_terrain(g.terrain->vertices(), g.terrain->indices())) {
            fail("Gelände oder GPU-Puffer konnte nicht aufgebaut werden"); return;
        }
        const int texture = g.renderer->texture_index(preview.texture);
        if (texture < 0) {
            if (!g.terrain_warning.empty()) g.terrain_warning += "; ";
            g.terrain_warning += "Basistextur nicht geladen; Gelände ohne Textur";
        }
        g.renderer->set_terrain_tex(texture);
        g.renderer->set_terrain_tile(preview.tile);
    } catch (const std::bad_alloc&) {
        g.terrain->clear();
        g.renderer->clear_terrain();
        g.terrain_memory_error = true;
        try { core::log_warn("Nicht genügend Speicher für die Gelände-Vorschau"); } catch (...) {}
    } catch (const std::length_error&) {
        g.terrain->clear();
        g.renderer->clear_terrain();
        g.terrain_memory_error = true;
        try { core::log_warn("Gelände-Vorschau überschreitet den Speicherbereich"); } catch (...) {}
    }
}

// Himmel/Nebel im Editor-Viewport aus der Karte übernehmen. Ersatzwerte
// betreffen nur den Renderer; die JSON-Daten bleiben unverändert.
void apply_map_atmosphere_editor() {
    const AtmospherePreview preview = atmosphere_preview_read(g.map_root);
    g.atmosphere_warning = !preview.warnings.empty();
    // Etappe 35: gleicher Himmel wie im Spiel (Verlauf statt Vollfarbe,
    // Wolken mit Schatten, Tageszeit, XP-Tönung) - world::sky_look.
    g.renderer->set_sky_look(world::sky_look(preview.sky_settings, preview.sky));
    g.renderer->set_fog(preview.fog_on, preview.fog_color, preview.fog_far);
    for (const std::string& warning : preview.warnings) core::log_warn("Atmosphäre: " + warning);
}

void open_map_props() {
    if (g.cur_map < 0 || g.cur_map >= static_cast<int>(g.map_files.size())) return;
    if (g.props_dlg) { SetForegroundWindow(g.props_dlg); return; }   // schon offen
    if (event_editor_open()) {
        MessageBoxW(g.main, L"Bitte zuerst den Event-Editor schließen.\n"
                            L"Karten-Eigenschaften können sonst dessen Datenzeiger ungültig machen.",
                    L"Karten-Eigenschaften", MB_OK | MB_ICONINFORMATION);
        return;
    }
    cancel_object_drag();

    g_enc_dlg = EncounterDlgState{};
    g_enc_dlg.syncing = true;
    g_enc_dlg.before = encounter_form_read(g.map_root.find("encounters"));
    g_enc_dlg.project = g.project_dir;
    g_enc_dlg.map_index = g.cur_map;
    g_enc_dlg.map_file = g.map_files[g.cur_map];

    WNDCLASSW wc{};
    wc.lpfnWndProc = dlg_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    // Etappe 36: Reiter statt einer überladenen Seite (XP-Kartenfenster ist
    // ebenfalls kompakt). Clientfläche in 96-DPI-Einheiten, DPI-skaliert.
    // B5: dazu Rand-Resize und Fenster-Scrollleisten — bei 200 % DPI auf kleinen
    // Schirmen waren "Übernehmen"/"Abbrechen" sonst nicht erreichbar.
    const DWORD window_style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME |
                               WS_MAXIMIZEBOX | WS_VSCROLL | WS_HSCROLL;
    const DWORD window_ex_style = WS_EX_DLGMODALFRAME;
    dlg_begin(g.main);
    RECT frame = dlg_frame(MAP_PROPS_CLIENT_WIDTH, MAP_PROPS_CLIENT_HEIGHT,
                           window_style, window_ex_style);
    const int W = static_cast<int>(frame.right - frame.left);
    const int H = static_cast<int>(frame.bottom - frame.top);
    // Auf dem aktuellen Bildschirm zentrieren und dessen Arbeitsfläche nutzen.
    RECT mr{};
    GetWindowRect(g.main, &mr);
    int x = static_cast<int>((mr.left + mr.right - W) / 2);
    int y = static_cast<int>((mr.top + mr.bottom - H) / 2);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(MonitorFromWindow(g.main, MONITOR_DEFAULTTONEAREST), &mi)) {
        const int left = static_cast<int>(mi.rcWork.left);
        const int top = static_cast<int>(mi.rcWork.top);
        const int right = std::max(left, static_cast<int>(mi.rcWork.right) - W);
        const int bottom = std::max(top, static_cast<int>(mi.rcWork.bottom) - H);
        x = std::clamp(x, left, right);
        y = std::clamp(y, top, bottom);
    }
    g_dlg = CreateWindowExW(window_ex_style, L"RuneEditorDlg",
                            L"Karten-Eigenschaften", window_style,
                            x, y, W, H,
                            g.main, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!g_dlg) return;
    g_dlg_view.ready = true;   // B5: Ausschnitt kennt die Inhaltsfläche

    // Etappe 36: Reiter wie in einem Eigenschaftsfenster. Jede Seite nutzt
    // dieselbe Fläche; die Steuerelemente sind 96-DPI-Einheiten (dlg_s).
    g_dlg_tabs = dlg_control(WC_TABCONTROLW, nullptr, WS_CLIPSIBLINGS, 8, 8, 564, 412, IDLG_TABS);
    {
        const wchar_t* pages[] = {L"Allgemein", L"Himmel && Licht", L"Ton", L"Zufallskämpfe", L"Block-Zonen"};
        for (int i = 0; i < 5; ++i) {
            TCITEMW item{};
            item.mask = TCIF_TEXT;
            item.pszText = const_cast<wchar_t*>(pages[i]);
            TabCtrl_InsertItem(g_dlg_tabs, i, &item);
        }
    }
    constexpr int L0 = 24, F0 = 150, TOP = 48;   // Beschriftung, Feld, erste Zeile

    // --- Seite 0: Allgemein -------------------------------------------------
    g_dlg_page = 0;
    dlg_label(L"Name", L0, TOP + 4, 120);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT | ES_AUTOHSCROLL, F0, TOP, 390, 24, IDLG_NAME);
    dlg_label(L"Breite (m)", L0, TOP + 40, 120);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, F0, TOP + 36, 90, 24, IDLG_WIDTH);
    dlg_label(L"Höhe (m)", 270, TOP + 40, 90);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, 370, TOP + 36, 90, 24, IDLG_HEIGHT);
    dlg_control(L"Button", L"Berge (Gelände-Rauschen)", BS_AUTOCHECKBOX, L0, TOP + 76, 300, 22, IDLG_BERGE);
    dlg_control(L"Button", L"Springen erlauben (manuell)", BS_AUTOCHECKBOX,
                334, TOP + 76, 220, 22, IDLG_JUMP_ALLOWED);
    dlg_label(L"Seed", L0, TOP + 110, 120);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, F0, TOP + 106, 90, 24, IDLG_SEED);
    dlg_label(L"Berg-Höhe (m)", 270, TOP + 110, 100);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, 370, TOP + 106, 90, 24, IDLG_AMP);
    dlg_label(L"Kommentar", L0, TOP + 148, 200);
    HWND note_edit = dlg_control(L"Edit", nullptr,
        WS_BORDER | WS_VSCROLL | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
        L0, TOP + 170, 516, 170, IDLG_NOTE);
    SendMessageW(note_edit, EM_SETLIMITTEXT, 0, 0);

    // --- Seite 1: Himmel & Licht (XP: Panorama, Fog, Screen Tone) ------------
    g_dlg_page = 1;
    dlg_label(L"Himmelfarbe", L0, TOP + 4, 120);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, F0, TOP, 90, 24, IDLG_PANCOL);
    dlg_control(L"Button", L"…", BS_PUSHBUTTON, F0 + 94, TOP, 30, 24, IDLG_PANCOL_PICK);
    dlg_label(L"Wolken (%)", L0, TOP + 40, 120);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, F0, TOP + 36, 60, 24, IDLG_SKY_CLOUDS);
    dlg_label(L"Wolkenschatten (%)", 270, TOP + 40, 140);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, 414, TOP + 36, 60, 24, IDLG_SKY_SHADOW);
    dlg_control(L"Button", L"Tageszeit festlegen", BS_AUTOCHECKBOX, L0, TOP + 76, 200, 22, IDLG_SKY_TIME_ON);
    dlg_label(L"Uhrzeit (0–24)", 270, TOP + 78, 140);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, 414, TOP + 74, 60, 24, IDLG_SKY_TIME);
    dlg_label(L"Bildtönung (XP Screen Tone)", L0, TOP + 114, 300);
    dlg_label(L"Rot", L0, TOP + 142, 40);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, L0 + 40, TOP + 138, 56, 24, IDLG_SKY_TONE_R);
    dlg_label(L"Grün", 140, TOP + 142, 44);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, 186, TOP + 138, 56, 24, IDLG_SKY_TONE_G);
    dlg_label(L"Blau", 262, TOP + 142, 40);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, 304, TOP + 138, 56, 24, IDLG_SKY_TONE_B);
    dlg_label(L"Grau", 380, TOP + 142, 40);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, 422, TOP + 138, 56, 24, IDLG_SKY_TONE_GRAY);
    dlg_control(L"Static", L"Farben −255…255, Grau 0…255. Nacht z. B. −68, −68, 0, 68.", 0,
                L0, TOP + 168, 516, 20, 0);
    dlg_control(L"Button", L"Nebel (Distanznebel)", BS_AUTOCHECKBOX, L0, TOP + 204, 300, 22, IDLG_FOG);
    dlg_label(L"Sichtweite (m)", L0, TOP + 238, 120);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, F0, TOP + 234, 90, 24, IDLG_FOGFAR);
    dlg_label(L"Nebelfarbe", 270, TOP + 238, 100);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, 370, TOP + 234, 90, 24, IDLG_FOGCOL);
    dlg_control(L"Button", L"…", BS_PUSHBUTTON, 464, TOP + 234, 30, 24, IDLG_FOGCOL_PICK);
    dlg_label(L"Wetter", L0, TOP + 276, 120);
    HWND cb_wtype = dlg_control(L"ComboBox", nullptr, CBS_DROPDOWNLIST | WS_VSCROLL,
                                F0, TOP + 272, 110, 200, IDLG_WTYPE);
    for (const wchar_t* wt : { L"kein", L"regen", L"schnee" })
        SendMessageW(cb_wtype, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wt));
    dlg_label(L"Intensität", 270, TOP + 276, 100);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, 370, TOP + 272, 60, 24, IDLG_WINT);
    dlg_control(L"Static", L"Änderungen erscheinen nach OK sofort im 3D-Fenster.", 0,
                L0, TOP + 316, 516, 20, 0);

    // --- Seite 2: Ton (XP: BGM/BGS automatisch wechseln) ---------------------
    g_dlg_page = 2;
    dlg_label(L"Musik (BGM)", L0, TOP + 4, 120);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT | ES_AUTOHSCROLL, F0, TOP, 390, 24, IDLG_BGM_NAME);
    dlg_label(L"Lautstärke", F0, TOP + 40, 90);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, F0 + 92, TOP + 36, 56, 24, IDLG_BGM_VOL);
    dlg_label(L"Pitch %", F0 + 170, TOP + 40, 64);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, F0 + 236, TOP + 36, 56, 24, IDLG_BGM_PITCH);
    dlg_label(L"Klang (BGS)", L0, TOP + 88, 120);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT | ES_AUTOHSCROLL, F0, TOP + 84, 390, 24, IDLG_BGS_NAME);
    dlg_label(L"Lautstärke", F0, TOP + 124, 90);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, F0 + 92, TOP + 120, 56, 24, IDLG_BGS_VOL);
    dlg_label(L"Pitch %", F0 + 170, TOP + 124, 64);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, F0 + 236, TOP + 120, 56, 24, IDLG_BGS_PITCH);
    dlg_control(L"Static", L"Datei z. B. bgm/dorf.ogg. Lautstärke 0–100, Pitch 50–150.\r\n"
                           L"Leerer Name = keine eigene Kartenmusik (laufende Musik bleibt).",
                0, L0, TOP + 168, 516, 44, 0);

    // --- Seite 3: Zufallskämpfe ----------------------------------------------
    g_dlg_page = 3;
    dlg_label(L"Schritte (Mittelwert)", L0, TOP + 4, 160);
    dlg_control(L"Edit", nullptr, WS_BORDER | ES_LEFT, 190, TOP, 90, 24, IDLG_ENC_STEPS);
    dlg_label(L"Leeres Feld = 30", 296, TOP + 4, 220);
    dlg_label(L"Projekt-Truppen (F9)", L0, TOP + 40, 260);
    dlg_control(L"ComboBox", nullptr, CBS_DROPDOWNLIST | WS_VSCROLL, L0, TOP + 62, 300, 180, IDLG_ENC_COMBO);
    dlg_control(L"Button", L"Hinzufügen", BS_PUSHBUTTON, 334, TOP + 61, 100, 27, IDLG_ENC_ADD);
    dlg_control(L"Button", L"Neu laden", BS_PUSHBUTTON, 440, TOP + 61, 100, 27, IDLG_ENC_RELOAD);
    dlg_control(L"Button", L"Datenbank (F9)", BS_PUSHBUTTON, 334, TOP + 94, 206, 27, IDLG_ENC_DB);
    dlg_control(L"Static", L"", 0, L0, TOP + 96, 300, 40, IDLG_ENC_STATUS);
    dlg_label(L"Kartenliste (eine Truppen-ID pro Zeile)", L0, TOP + 142, 400);
    HWND troops_edit = dlg_control(L"Edit", nullptr,
        WS_BORDER | WS_VSCROLL | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
        L0, TOP + 164, 516, 120, IDLG_ENC_TROOPS);
    SendMessageW(troops_edit, EM_SETLIMITTEXT, 0, 0);
    const bool bad_encounter = g_enc_dlg.before.bad_object || g_enc_dlg.before.bad_troops ||
                               g_enc_dlg.before.bad_steps;
    dlg_control(L"Static", bad_encounter
        ? L"Altdaten ungültig/nicht darstellbar – Änderung nur nach Rückfrage."
        : L"Leere Liste = keine Zufallskämpfe. Mehrfach genannt = häufiger.",
        0, L0, TOP + 292, 516, 40, 0);

    // --- Seite 4: Block-Zonen --------------------------------------------------
    // #Nummern bleiben beim Editieren und Umordnen an der jeweiligen Zone;
    // neue Zeilen ohne Nummer anlegen. Zusatzdaten bleiben so zugeordnet.
    g_dlg_page = 4;
    dlg_control(L"Static", L"Eine Zone pro Zeile: x, z, Breite, Tiefe (Meter). „#n“ am Anfang behalten.", 0,
                L0, TOP + 4, 516, 20, IDLG_BLOCK_LABEL);
    HWND blocked_edit = dlg_control(L"Edit", nullptr,
        WS_BORDER | WS_VSCROLL | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
        L0, TOP + 28, 516, 312, IDLG_BLOCKED);
    SendMessageW(blocked_edit, EM_SETLIMITTEXT, 0, 0);

    // --- immer sichtbar --------------------------------------------------------
    g_dlg_page = -1;
    dlg_control(L"Static", L"Nach OK mit Strg+S speichern.", 0, 12, 438, 300, 20, 0);
    dlg_control(L"Button", L"OK", BS_DEFPUSHBUTTON, 380, 430, 90, 30, IDLG_OK);
    dlg_control(L"Button", L"Abbrechen", BS_PUSHBUTTON, 480, 430, 92, 30, IDLG_CANCEL);
    dlg_show_page(0);

    // Originalzahlen ohne int-/uint-Casts anzeigen. Nicht editierte Werte
    // (auch große Integer) bleiben beim OK bytegetreu im JSON-Baum erhalten.
    const JsonValue* t = g.map_root.find("terrain");
    if (t && !t->is_obj()) t = nullptr;
    const JsonValue* size = t ? t->find("size") : nullptr;
    const JsonValue* width = t ? t->find("width") : nullptr;
    const JsonValue* height = t ? t->find("height") : nullptr;
    if (!width || width->is_null()) width = size;
    if (!height || height->is_null()) height = size;
    dlg_set_text(IDLG_NAME, g.map_root.find("name") ? g.map_root.find("name")->str : "");
    dlg_set_text(IDLG_WIDTH, map_props_number_display(width, 240));
    dlg_set_text(IDLG_HEIGHT, map_props_number_display(height, 240));
    const JsonValue* amplitude = t ? t->find("amplitude") : nullptr;
    const double amp = amplitude ? amplitude->number(0.0) : 0.0;
    CheckDlgButton(g_dlg, IDLG_BERGE, amp != 0.0 ? BST_CHECKED : BST_UNCHECKED);
    dlg_set_text(IDLG_SEED, map_props_number_display(t ? t->find("seed") : nullptr, 7));
    dlg_set_text(IDLG_AMP, map_props_number_display(amplitude, 0.0));
    // Etappe 39: nur ein echtes Bool schaltet das Flag an; alte/null-Werte
    // bleiben aus und werden ohne Berührung nicht umgeschrieben.
    const JsonValue* jump = g.map_root.find("jump_allowed");
    CheckDlgButton(g_dlg, IDLG_JUMP_ALLOWED,
                   (jump && jump->type == JsonValue::Type::Bool && jump->b)
                       ? BST_CHECKED : BST_UNCHECKED);

    const JsonValue* fog = g.map_root.find("fog");
    if (fog && !fog->is_obj()) fog = nullptr;
    const JsonValue* fon = fog ? fog->find("on") : nullptr;
    CheckDlgButton(g_dlg, IDLG_FOG, (fon && fon->type == JsonValue::Type::Bool && fon->b)
                                     ? BST_CHECKED : BST_UNCHECKED);
    dlg_set_text(IDLG_FOGFAR, map_props_number_display(fog ? fog->find("far") : nullptr, 180.0));
    dlg_set_text(IDLG_FOGCOL, map_props_color_display(fog ? fog->find("color") : nullptr, 0xBFD8EC));
    const JsonValue* pan = g.map_root.find("panorama");
    if (pan && !pan->is_obj()) pan = nullptr;
    dlg_set_text(IDLG_PANCOL, map_props_color_display(pan ? pan->find("color") : nullptr, 0x3D6FB5));

    // Etappe 17h: Wetter-Typ + Intensität aus dem Karten-JSON.
    {
        const JsonValue* w = g.map_root.find("weather");
        const std::string wt = w ? (w->find("type") ? w->find("type")->str : "kein")
                                : std::string("kein");
        int sel = 0;
        if (wt == "regen")  sel = 1;
        if (wt == "schnee") sel = 2;
        SendMessageW(GetDlgItem(g_dlg, IDLG_WTYPE), CB_SETCURSEL, sel, 0);
        dlg_set_text(IDLG_WINT, map_props_number_display(w && w->is_obj() ? w->find("intensity") : nullptr, 1.0));
    }

    const JsonValue* note = g.map_root.find("note");
    dlg_set_text(IDLG_NOTE, note ? note->str : "");

    // Etappe 36: Himmel & Licht aus "sky".
    {
        MapPropsForm sky_form;
        map_props_sky_display(g.map_root, sky_form);
        dlg_set_text(IDLG_SKY_CLOUDS, sky_form.sky_clouds);
        dlg_set_text(IDLG_SKY_SHADOW, sky_form.sky_cloud_shadow);
        CheckDlgButton(g_dlg, IDLG_SKY_TIME_ON, sky_form.sky_time_on ? BST_CHECKED : BST_UNCHECKED);
        dlg_set_text(IDLG_SKY_TIME, sky_form.sky_time);
        dlg_set_text(IDLG_SKY_TONE_R, sky_form.sky_tone_r);
        dlg_set_text(IDLG_SKY_TONE_G, sky_form.sky_tone_g);
        dlg_set_text(IDLG_SKY_TONE_B, sky_form.sky_tone_b);
        dlg_set_text(IDLG_SKY_TONE_GRAY, sky_form.sky_tone_gray);
    }

    // Etappe 21: Kartenmusik aus dem Karten-JSON (fehlt sie, bleibt das Feld leer
    // und die Karte erbt die laufende Musik).
    {
        auto lade_musik = [](const JsonValue& root, const char* feld, int id_name,
                             int id_vol, int id_pitch) {
            const JsonValue* e = root.find(feld);
            const bool objekt = e && e->is_obj();
            const JsonValue* name = objekt ? e->find("name") : nullptr;
            dlg_set_text(id_name, name && name->type == JsonValue::Type::Str ? name->str
                                                                             : std::string());
            dlg_set_text(id_vol, map_props_number_display(objekt ? e->find("volume") : nullptr, 100.0));
            dlg_set_text(id_pitch, map_props_number_display(objekt ? e->find("pitch") : nullptr, 100.0));
        };
        lade_musik(g.map_root, "bgm", IDLG_BGM_NAME, IDLG_BGM_VOL, IDLG_BGM_PITCH);
        lade_musik(g.map_root, "bgs", IDLG_BGS_NAME, IDLG_BGS_VOL, IDLG_BGS_PITCH);
    }

    // Unlesbare/lange Altwerte niemals durch das Windows-Editlimit
    // abschneiden. Die Textform enthält für jede alte Zone eine Marke.
    {
        const std::string zeilen = blocked_form_read(g.map_root.find("blocked"));
        dlg_set_text(IDLG_BLOCKED, zeilen);
        if (dlg_text_long(IDLG_BLOCKED) != zeilen) {
            EnableWindow(GetDlgItem(g_dlg, IDLG_BLOCKED), FALSE);
            SetDlgItemTextW(g_dlg, IDLG_BLOCK_LABEL,
                            L"Block-Zonen zu lang/nicht darstellbar — unverändert geschützt");
        }
    }

    dlg_set_text(IDLG_ENC_STEPS, g_enc_dlg.before.steps);
    dlg_set_text(IDLG_ENC_TROOPS, g_enc_dlg.before.troops);
    encounter_refresh_choices();
    g_enc_dlg.props_before = dlg_map_props_form();
    g_enc_dlg.syncing = false;
    g.props_dlg = g_dlg;      // moduslos: Hauptschleife rendert weiter
    g.dlg_mode = 1;
    if (g.map_tree) EnableWindow(g.map_tree, FALSE);
    maptree_update_buttons();
    event_view_update(g_dlg_view, g_dlg);   // B5: Scrollleisten stellen
    tooltip_attach(g_dlg);   // B9
    ShowWindow(g_dlg, SW_SHOW);
    SetFocus(GetDlgItem(g_dlg, IDLG_NAME));
}

// Werte aus dem offenen Eigenschaften-Dialog in die Karte übernehmen (OK).
// Bei Fehler oder abgelehnter Rückfrage bleibt der Dialog geöffnet und die
// gesamte Karte unverändert.
bool apply_props_from_dlg() {
    HWND dlg = g.props_dlg;
    if (!dlg) return false;
    if (g_enc_dlg.project != g.project_dir || g_enc_dlg.map_index != g.cur_map ||
        g.cur_map < 0 || g.cur_map >= static_cast<int>(g.map_files.size()) ||
        g_enc_dlg.map_file != g.map_files[g.cur_map]) {
        MessageBoxW(dlg, L"Die Karte oder das Projekt hat sich geändert. "
                         L"Bitte den Dialog abbrechen und erneut öffnen.",
                    L"Karten-Eigenschaften", MB_OK | MB_ICONWARNING);
        return false;
    }

    // Erst ALLE neuen Felder prüfen und Rückfragen stellen, bevor irgendein
    // Kartenwert geändert wird. Abbrechen lässt auch Name/Terrain unangetastet.
    const std::uint64_t project_epoch = g.project_epoch, map_epoch = g.map_epoch;
    const std::string troops_text = dlg_text_long(IDLG_ENC_TROOPS);
    const std::string steps_text = dlg_text_long(IDLG_ENC_STEPS);
    const bool troops_touched = g_enc_dlg.troops_touched, steps_touched = g_enc_dlg.steps_touched;
    EncounterEdit enc = encounter_form_prepare(g.map_root.find("encounters"), g_enc_dlg.before,
        troops_text, steps_text, troops_touched, steps_touched);
    if (!enc.ok) {
        MessageBoxW(dlg, utf8_to_wide(enc.error).c_str(), L"Zufallskämpfe",
                    MB_OK | MB_ICONWARNING);
        dlg_focus_field(dlg, enc.troops_error ? IDLG_ENC_TROOPS : IDLG_ENC_STEPS);
        return false;
    }
    const MapPropsForm props = dlg_map_props_form();
    const MapPropsCheck general_check = map_props_check(g.map_root, g_enc_dlg.props_before, props);
    if (!general_check.ok) {
        MessageBoxW(dlg, utf8_to_wide(general_check.error).c_str(), L"Karten-Eigenschaften",
                    MB_OK | MB_ICONWARNING);
        int focus = IDLG_NAME;
        if (general_check.field == "width") focus = IDLG_WIDTH;
        else if (general_check.field == "height") focus = IDLG_HEIGHT;
        else if (general_check.field == "seed") focus = IDLG_SEED;
        else if (general_check.field == "amplitude") focus = IDLG_AMP;
        else if (general_check.field == "fog_on") focus = IDLG_FOG;
        else if (general_check.field == "fog_far") focus = IDLG_FOGFAR;
        else if (general_check.field == "fog_color") focus = IDLG_FOGCOL;
        else if (general_check.field == "panorama_color") focus = IDLG_PANCOL;
        else if (general_check.field == "weather_type") focus = IDLG_WTYPE;
        else if (general_check.field == "weather_intensity") focus = IDLG_WINT;
        else if (general_check.field == "note") focus = IDLG_NOTE;
        else if (general_check.field == "jump_allowed") focus = IDLG_JUMP_ALLOWED;
        else if (general_check.field == "bgm") focus = IDLG_BGM_NAME;
        else if (general_check.field == "bgs") focus = IDLG_BGS_NAME;
        else if (general_check.field == "sky_clouds") focus = IDLG_SKY_CLOUDS;
        else if (general_check.field == "sky_cloud_shadow") focus = IDLG_SKY_SHADOW;
        else if (general_check.field == "sky_time") focus = IDLG_SKY_TIME;
        else if (general_check.field == "sky_tone_r") focus = IDLG_SKY_TONE_R;
        else if (general_check.field == "sky_tone_g") focus = IDLG_SKY_TONE_G;
        else if (general_check.field == "sky_tone_b") focus = IDLG_SKY_TONE_B;
        else if (general_check.field == "sky_tone_gray") focus = IDLG_SKY_TONE_GRAY;
        dlg_focus_field(dlg, focus);   // Etappe 36: richtigen Reiter zeigen
        return false;
    }
    const BlockedEdit blocked = blocked_form_prepare(g.map_root.find("blocked"),
                                                     g_enc_dlg.props_before.blocked, props.blocked);
    if (!blocked.ok) {
        MessageBoxW(dlg, utf8_to_wide(blocked.error).c_str(), L"Block-Zonen",
                    MB_OK | MB_ICONWARNING);
        dlg_focus_field(dlg, IDLG_BLOCKED);
        return false;
    }
    if (blocked.changed && (blocked.removed || blocked.replaces_invalid_entries ||
                            blocked.replaces_invalid_list)) {
        std::wstring text = L"Beim Übernehmen gehen vorhandene Block-Zonen oder ungültige Altdaten verloren:";
        if (blocked.removed) text += L"\r\n• Entfernte Einträge: " + std::to_wstring(blocked.removed);
        if (blocked.replaces_invalid_entries)
            text += L"\r\n• Ersetzte ungültige Einträge: " + std::to_wstring(blocked.replaces_invalid_entries);
        if (blocked.replaces_invalid_list) text += L"\r\n• Ungültige alte Liste wird ersetzt";
        text += L"\r\n\r\nZusatzdaten entfernter/ersetzter Einträge gehen verloren. Trotzdem übernehmen?";
        if (data_prompt(dlg, text.c_str(), L"Block-Zonen",
                        MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES) return false;
    }
    if (enc.replaces_invalid && data_prompt(dlg,
        L"Die vorhandenen Begegnungsdaten sind ungültig oder nicht vollständig "
        L"darstellbar. Das bearbeitete Feld bzw. Begegnungsobjekt wird ersetzt.\r\n\r\n"
        L"Trotzdem übernehmen?", L"Zufallskämpfe",
        MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES) return false;

    const JsonValue* ids = enc.troops_changed ? enc.value.find("troops") : nullptr;
    if (ids && ids->is_arr() && !ids->arr.empty()) {
        // Während F2 offen war, kann die F9-Datenbank geändert worden sein.
        // Vor der Warnung stets noch einmal den gespeicherten Stand lesen.
        JsonValue db;
        std::wstring status;
        if (!encounter_read_database(db, status)) {
            const std::wstring text = status +
                L"\r\n\r\nDie Truppen können nicht geprüft werden. Trotzdem übernehmen?";
            if (data_prompt(dlg, text.c_str(), L"Zufallskämpfe",
                            MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES) return false;
        } else {
            const std::vector<std::string> unknown = encounter_unknown_troops(*ids, db);
            if (!unknown.empty()) {
                std::wstring text = L"Diese Truppen fehlen in der gespeicherten Datenbank:\r\n";
                const size_t limit = std::min<size_t>(unknown.size(), 5);
                for (size_t i = 0; i < limit; ++i) {
                    std::wstring id = utf8_to_wide(unknown[i]);
                    if (id.size() > 80) id = id.substr(0, 80) + L"…";
                    text += L"\r\n• " + id;
                }
                if (unknown.size() > limit) text += L"\r\n… und weitere.";
                text += L"\r\n\r\nIm Spiel kann dafür möglicherweise kein Kampf starten. "
                        L"Trotzdem übernehmen?";
                if (data_prompt(dlg, text.c_str(), L"Zufallskämpfe",
                                MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES) return false;
            }
        }
    }

    // MessageBox-Schleifen können bereits zugestellte Nachrichten verarbeiten.
    // Ein inzwischen geänderter Entwurf darf nicht durch den alten Snapshot
    // überschrieben und beim Schließen des Dialogs verloren werden.
    if (!IsWindow(dlg) || g.props_dlg != dlg || g.project_epoch != project_epoch || g.map_epoch != map_epoch)
        return false;
    if (!(dlg_map_props_form() == props) || dlg_text_long(IDLG_ENC_TROOPS) != troops_text ||
        dlg_text_long(IDLG_ENC_STEPS) != steps_text || g_enc_dlg.troops_touched != troops_touched ||
        g_enc_dlg.steps_touched != steps_touched) {
        data_prompt(dlg, L"Das Formular wurde während der Rückfrage geändert. "
                         L"Bitte die Eingaben erneut prüfen und bestätigen.",
                    L"Karten-Eigenschaften", MB_OK | MB_ICONWARNING);
        return false;
    }

    {
        JsonValue& root = g.map_root;
        // Z8: Schnappschuss VOR dem Anwenden; abgelegt wird er erst, wenn
        // wirklich etwas geändert wurde (kein leeres Undo bei "OK" ohne Änderung).
        const std::string vorher = json_write(root);
        const MapPropsChanges general = map_props_apply(root, g_enc_dlg.props_before, props, blocked);

        // Fehlende/null/unbearbeitete Encounter-Felder bleiben unverändert;
        // beim Ändern behält enc auch unbekannte Eigenschaften und Duplikate.
        if (enc.changed) root.set("encounters", std::move(enc.value));
        if (!general.changed && !enc.changed) return true;
        push_undo_text("Karten-Eigenschaften geändert", vorher);

        // set()/erase() können die Wurzel-Vector-Einträge verschieben. Der
        // Objektzeiger muss vor dem nächsten Rendern neu geholt werden.
        g.objects = root.find("objects");
        if (!g.objects || !g.objects->is_arr()) {
            g.objects = &root.set("objects", JsonValue::make_arr());
        }
        g.dirty = true;
        if (general.terrain) regen_terrain();
        if (general.atmosphere) apply_map_atmosphere_editor();
        issues_scan_map();
        if (general.name && g.cur_map < static_cast<int>(g.map_names.size())) {
            g.map_names[g.cur_map] = props.name;
            rebuild_map_menu();
        }
        update_title();
        core::log_info("Karten-Eigenschaften geändert");
    }
    return true;
}

// Neue Karte: kleiner Dialog (Name, Breite, Höhe, Berge) -> JSON-Datei.
void open_map_new(const std::string& parent_file) {
    if (g.props_dlg) { SetForegroundWindow(g.props_dlg); return; }   // schon offen
    cancel_object_drag();
    if (!resolve_object_edits()) return;
    g.map_new_parent = parent_file;   // B3: Unterkarte unter dieser Eltern-Datei (leer = oberste Ebene)

    WNDCLASSW wc{};
    wc.lpfnWndProc = dlg_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorDlgNew";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    // Etappe 36: DPI-gerecht (Client 370 x 214 in 96-DPI-Einheiten).
    // B5: dazu Rand-Resize und Scrollleisten über dasselbe dlg_*-Gerüst wie F2.
    const DWORD new_style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME |
                            WS_MAXIMIZEBOX | WS_VSCROLL | WS_HSCROLL;
    dlg_begin(g.main);
    const RECT frame = dlg_frame(MAP_NEW_CLIENT_WIDTH, MAP_NEW_CLIENT_HEIGHT,
                                 new_style, WS_EX_DLGMODALFRAME);
    const int W = static_cast<int>(frame.right - frame.left), H = static_cast<int>(frame.bottom - frame.top);
    RECT mr;
    GetWindowRect(g.main, &mr);
    g_dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RuneEditorDlgNew", L"Neue Karte",
                            new_style,
                            (mr.left + mr.right - W) / 2, (mr.top + mr.bottom - H) / 2, W, H,
                            g.main, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!g_dlg) return;
    g_dlg_view.ready = true;   // B5: Ausschnitt kennt die Inhaltsfläche

    dlg_label(L"Name", 16, 16, 100);
    dlg_control(L"Edit", L"Neue Karte", WS_BORDER | ES_LEFT, 120, 12, 230, 24, IDLG_NAME);
    dlg_label(L"Breite (m)", 16, 48, 100);
    dlg_control(L"Edit", L"240", WS_BORDER | ES_LEFT, 120, 44, 90, 24, IDLG_WIDTH);
    dlg_label(L"Höhe (m)", 16, 80, 100);
    dlg_control(L"Edit", L"240", WS_BORDER | ES_LEFT, 120, 76, 90, 24, IDLG_HEIGHT);
    dlg_control(L"Button", L"Berge erzeugen", BS_AUTOCHECKBOX,
                16, 110, 240, 22, IDLG_BERGE);
    dlg_control(L"Button", L"OK", BS_DEFPUSHBUTTON, 160, 170, 90, 30, IDLG_OK);
    dlg_control(L"Button", L"Abbrechen", BS_PUSHBUTTON, 260, 170, 90, 30, IDLG_CANCEL);

    g.props_dlg = g_dlg;      // moduslos: Hauptschleife rendert weiter
    g.dlg_mode = 2;
    if (g.map_tree) EnableWindow(g.map_tree, FALSE);
    maptree_update_buttons();
    event_view_update(g_dlg_view, g_dlg);   // B5: Scrollleisten stellen
    tooltip_attach(g_dlg);   // B9
    ShowWindow(g_dlg, SW_SHOW);
    SetFocus(GetDlgItem(g_dlg, IDLG_NAME));
}

// Neue Karte aus dem Dialog anlegen (OK).
bool apply_new_from_dlg() {
    if (g.cur_map >= 0 && !prepare_map_departure()) return false;
    const std::string previous = g.cur_map >= 0 && g.cur_map < static_cast<int>(g.map_files.size())
                                     ? g.map_files[static_cast<size_t>(g.cur_map)] : std::string();
    // nächste freie ID: welt01, welt02, ...
    int n = 1;
    std::string id;
    char buf[32];
    do {
        std::snprintf(buf, sizeof(buf), "welt%02d", n++);
        id = buf;
    } while (std::find(g.map_files.begin(), g.map_files.end(), id + ".json") != g.map_files.end() ||
             file_path_exists(g.project_dir + "\\maps\\" + id + ".json"));

    double width, height;
    if (!map_props_number(dlg_text(IDLG_WIDTH), width) ||
        !map_props_number(dlg_text(IDLG_HEIGHT), height) ||
        width < 60.0 || height < 60.0 ||
        !world::terrain_plan(width, height, 192, 7, 0).ok()) {
        MessageBoxW(g_dlg, L"Breite/Höhe müssen mindestens 60 und höchstens 10000 betragen; "
                            L"auch das Seitenverhältnis muss zum Terrain-Raster passen.",
                    L"Neue Karte", MB_OK | MB_ICONWARNING);
        return false;
    }
    const bool berge = IsDlgButtonChecked(g_dlg, IDLG_BERGE) == BST_CHECKED;

    JsonValue map = JsonValue::make_obj();
    map.set("name", JsonValue::make_str(dlg_text(IDLG_NAME).empty() ? "Neue Karte" : dlg_text(IDLG_NAME)));
    JsonValue ter = JsonValue::make_obj();
    ter.set("width", JsonValue::make_num(width, false));
    ter.set("height", JsonValue::make_num(height, false));
    ter.set("resolution", JsonValue::make_num(192, true));
    ter.set("seed", JsonValue::make_num(static_cast<double>(GetTickCount() % 9999 + 1), true));
    ter.set("amplitude", JsonValue::make_num(berge ? 18.0 : 0.0, false));
    map.set("terrain", ter);
    map.set("objects", JsonValue::make_arr());
    map.set("events", JsonValue::make_arr());
    JsonValue start = JsonValue::make_obj();
    start.set("x", JsonValue::make_num(0.0, false));
    start.set("z", JsonValue::make_num(0.0, false));
    map.set("start", start);
    JsonValue fog = JsonValue::make_obj();
    fog.set("on", JsonValue::make_bool(false));
    fog.set("far", JsonValue::make_num(180.0, false));
    fog.set("color", JsonValue::make_num(0xBFD8EC, true));
    map.set("fog", fog);
    JsonValue pan = JsonValue::make_obj();
    pan.set("color", JsonValue::make_num(0x3D6FB5, true));
    map.set("panorama", pan);
    map.set("note", JsonValue::make_str(""));

    if (!editor_json_utf8(map) || !editor_json_serializable(map)) {
        data_prompt(g_dlg, L"Die neue Karte enthält ungültiges Unicode oder eine nicht darstellbare Zahl.",
                    L"Neue Karte", MB_OK | MB_ICONERROR);
        return false;
    }
    const std::string directory = g.project_dir + "\\maps";
    const std::string path = directory + "\\" + id + ".json";
    DocumentStore store;
    DocumentSnapshot missing; // Keine bestehende Karte darf ersetzt werden.
    DocumentRecovery recovery;
    assets::Result result = store.open(g.root, g.project_name, true, id + ".json");
    if (result == assets::Result::Ok) result = store.save(missing, json_write(map), recovery);
    if (result != assets::Result::Ok) {
        core::log_error("Neue Karte nicht sicher schreibbar oder bereits vorhanden: " + path);
        document_result_notice(g_dlg, L"Neue Karte nicht angelegt", result, recovery, directory);
        return false;
    }
    document_result_notice(g_dlg, L"Neue Karte angelegt", result, recovery, directory);
    core::log_info("Neue Karte angelegt: " + id);
    scan_maps();
    const auto old = std::find(g.map_files.begin(), g.map_files.end(), previous);
    g.cur_map = old == g.map_files.end() ? -1 : static_cast<int>(old - g.map_files.begin());
    rebuild_map_menu();
    const auto created = std::find(g.map_files.begin(), g.map_files.end(), id + ".json");
    if (created == g.map_files.end() ||
        !load_map(static_cast<int>(created - g.map_files.begin()), true)) {
        MessageBoxW(g_dlg, L"Die Karte wurde angelegt, konnte aber nicht geladen werden.",
                    L"Neue Karte", MB_OK | MB_ICONERROR);
        maptree_select_current();
        return false;
    }
    // B3: Neue Unterkarte direkt hinter die Elternkarte hängen (Tiefe = Eltern+1).
    // Gleiche Zielrechnung wie das Drag&Drop-Umhängen; das Dokument speichert
    // Tiefen und Reihenfolge und lässt die aktuelle Karte (die neue) mitwandern.
    if (!g.map_new_parent.empty()) {
        const std::string parent = g.map_new_parent;
        g.map_new_parent.clear();
        const auto pit = std::find(g.map_files.begin(), g.map_files.end(), parent);
        const auto cit = std::find(g.map_files.begin(), g.map_files.end(), id + ".json");
        if (pit != g.map_files.end() && cit != g.map_files.end()) {
            const int p = static_cast<int>(pit - g.map_files.begin());
            const int c = static_cast<int>(cit - g.map_files.begin());
            const int eltern_zeile = g.map_doc.row_of_card(p);
            if (eltern_zeile >= 0 && g.map_doc.row_depth(eltern_zeile) < MAP_TREE_MAX_DEPTH)
                maptree_move_card(c, p, true);   // Kind direkt hinter die Elternkarte
        }
    }
    sync_object_list();
    sync_property_fields();
    update_title();
    status_mode(L"Neue Karte angelegt");
    return true;
}

// B3: Alle Zeilen auswählen (Strg+A). Die Rechnung steht im Dokument.
void maptree_select_all() {
    const int n = static_cast<int>(g.map_doc.rows.size());
    if (n <= 0) return;
    g.map_doc.sel.rows.clear();
    for (int i = 0; i < n; ++i) g.map_doc.sel.rows.push_back(i);
    g.map_doc.sel.anchor = 0;
    maptree_apply_selection();
    maptree_update_buttons();
    status_mode((std::to_wstring(n) + L" Zeilen ausgewählt").c_str());
}

// B3: Gruppe (Ordner) anlegen. Der Name kommt aus einem kleinen Eingabefenster;
// die Gruppe landet hinter der Zielzeile auf gleicher Tiefe. Karten werden
// nicht angefasst - sie lassen sich danach hineinziehen.
void maptree_new_group(int nach_zeile) {
    if (g.props_dlg || g.project_dir.empty()) return;
    std::wstring name;
    if (!editor_prompt_text(g.main, L"Neue Gruppe", L"Name der Gruppe:", L"Gruppe", name)) return;
    const std::string utf8 = wide_to_utf8(name);
    if (utf8.empty()) return;
    const int zeile = g.map_doc.add_group(utf8, nach_zeile);
    if (zeile < 0) return;
    maptree_sync_from_doc();
    if (!map_tree_save()) return;
    maptree_fill();
    status_mode((L"Gruppe angelegt: " + name).c_str());
}

// B3: Mehrere Zeilen löschen (Karten und Gruppen samt ihrer Teilbäume).
// Dieselben Schutzregeln wie beim Einzel-Löschen: erst fragen, dann die
// Dateikonflikte je Karte prüfen, Epoch nachziehen. Gruppen haben keine Datei.
void delete_map_selection() {
    if (g.props_dlg || g.project_dir.empty()) return;
    const std::vector<int> karten = g.map_doc.selection_cards();
    const std::vector<int> zeilen = g.map_doc.selection_covered();
    if (zeilen.empty()) return;
    const std::uint64_t map_epoch = g.map_epoch, project_epoch = g.project_epoch;
    // Die Rückfrage nennt jede betroffene Karte - ein Ordner nimmt seinen
    // Inhalt mit, das darf nicht überraschen.
    std::wstring text = std::to_wstring(zeilen.size()) + L" Zeilen wirklich löschen?";
    if (!karten.empty()) {
        text += L"\r\n\r\nBetroffene Karten:";
        for (int card : karten) {
            if (card < 0 || card >= static_cast<int>(g.map_names.size())) continue;
            text += L"\r\n  " + utf8_to_wide(g.map_names[static_cast<size_t>(card)]);
        }
    }
    if (g.dirty || object_form_pending() || event_editor_pending())
        text += L"\r\nAuch ungespeicherte Änderungen und Formulareingaben gehen verloren.";
    if (data_prompt(g.main, text.c_str(), L"Auswahl löschen",
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    if (g.project_epoch != project_epoch || g.map_epoch != map_epoch) return;

    // Dateien zuerst löschen. Schlägt eine fehl, bleibt der Baum unverändert -
    // es gibt dann keine halb gelöschte Auswahl.
    const std::string directory = g.project_dir + "\\maps";
    std::vector<std::string> geloescht;
    for (int card : karten) {
        if (card < 0 || card >= static_cast<int>(g.map_files.size())) continue;
        const std::string filename = g.map_files[static_cast<size_t>(card)];
        const bool aktuell = card == g.cur_map;
        DocumentStore store;
        DocumentRecovery recovery;
        assets::Result result = store.open(g.root, g.project_name, true, filename);
        if (result == assets::Result::Ok) {
            // Nur die geladene Karte hat eine geladene Fassung, gegen die ein
            // externer Wechsel auffallen kann. Für die übrigen ist der gerade
            // gelesene Stand die Ausgangsfassung - sonst würde jede Karte
            // fälschlich einen Konflikt melden.
            bool baseline_present = g.map_disk_present;
            std::string baseline = g.map_disk_text;
            if (!aktuell) {
                DocumentSnapshot stand;
                const assets::Result gelesen = store.observe(stand);
                if (gelesen != assets::Result::Ok) {
                    document_result_notice(g.main, L"Auswahl nicht gelöscht", gelesen, recovery, directory);
                    return;
                }
                baseline_present = stand.present;
                baseline = stand.bytes;
            }
            const DocumentOutcome outcome = document_erase_confirmed(
                store, baseline_present, baseline, [] {
                    return data_prompt(g.main, L"Eine Kartendatei wurde seit dem Laden oder Speichern extern geändert. "
                                               L"Auch die externen Änderungen wirklich löschen?",
                                       L"Karten-Dateikonflikt", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES;
                }, recovery);
            if (outcome.cancelled) return;
            result = outcome.result;
        }
        if (result != assets::Result::Ok) {
            document_result_notice(g.main, L"Auswahl nicht gelöscht", result, recovery, directory);
            return;
        }
        geloescht.push_back(filename);
        core::log_info("Karte gelöscht (Auswahl): " + directory + "\\" + filename);
    }
    // Baum und Projekt nachziehen. Die Karten sind weg, also muss der Baum
    // sie auch verlieren; das Dokument hält die Gruppenzeilen konsistent.
    cancel_object_drag();
    close_event_editor();
    ++g.map_epoch;
    const bool aktuelle_weg = std::find(geloescht.begin(), geloescht.end(),
                                        g.cur_map >= 0 && static_cast<size_t>(g.cur_map) < g.map_files.size()
                                            ? g.map_files[static_cast<size_t>(g.cur_map)] : std::string())
                              != geloescht.end();
    g.map_doc.delete_selection();
    maptree_sync_from_doc();
    if (aktuelle_weg) {
        g.cur_map = -1;
        g.sel_obj = -1;
        g.dirty = false;
        undo_history_clear(g.undo);
        undo_history_refresh();   // B9: offenes Verlaufs-Fenster leeren
        g.objects = nullptr;
        g.map_root = JsonValue{};
        g.map_disk_present = false;
        g.map_disk_text.clear();
        g.terrain_error.clear();
        g.terrain_warning.clear();
        g.terrain_memory_error = false;
        g.terrain_field_warning = false;
        g.atmosphere_warning = false;
        g.terrain->clear();
        g.renderer->clear_terrain();
    }
    if (!map_tree_save()) return;
    scan_maps();
    rebuild_map_menu();
    if (g.cur_map < 0 && !g.map_files.empty()) load_map(0, true);
    sync_object_list();
    sync_property_fields();
    update_title();
    status_mode((std::to_wstring(zeilen.size()) + L" Zeilen gelöscht").c_str());
}

void delete_current_map() {
    if (g.cur_map < 0 || g.cur_map >= static_cast<int>(g.map_files.size())) return;
    const std::string filename = g.map_files[g.cur_map];
    const std::uint64_t map_epoch = g.map_epoch, project_epoch = g.project_epoch;
    const std::string name = g.cur_map < static_cast<int>(g.map_names.size())
                                 ? g.map_names[g.cur_map] : "?";
    std::wstring text = L"Karte \"" + utf8_to_wide(name) + L"\" wirklich löschen?";
    if (g.dirty || object_form_pending() || event_editor_pending())
        text += L"\r\nAuch ungespeicherte Änderungen und Formulareingaben gehen verloren.";
    const int r = data_prompt(g.main, text.c_str(), L"Karte löschen",
                              MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);
    if (r != IDYES) return;
    if (g.project_epoch != project_epoch || g.map_epoch != map_epoch || g.cur_map < 0 ||
        g.cur_map >= static_cast<int>(g.map_files.size()) || g.map_files[g.cur_map] != filename) return;
    const std::string directory = g.project_dir + "\\maps";
    const std::string path = directory + "\\" + filename;
    DocumentStore store;
    DocumentRecovery recovery;
    assets::Result result = store.open(g.root, g.project_name, true, filename);
    if (result == assets::Result::Ok) {
        const DocumentOutcome outcome = document_erase_confirmed(
            store, g.map_disk_present, g.map_disk_text, [] {
                return data_prompt(g.main, L"Die Kartendatei wurde seit dem Laden oder Speichern extern geändert. "
                                           L"Auch die externen Änderungen wirklich löschen?",
                                   L"Karten-Dateikonflikt", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES;
            }, recovery);
        if (outcome.cancelled) return;
        result = outcome.result;
    }
    if (result != assets::Result::Ok) {
        document_result_notice(g.main, L"Karte nicht gelöscht", result, recovery, directory);
        return;
    }
    core::log_info("Karte gelöscht: " + path);
    document_result_notice(g.main, L"Karte gelöscht", result, recovery, directory);
    cancel_object_drag();
    close_event_editor();
    ++g.map_epoch;
    g.cur_map = -1;
    g.sel_obj = -1;
    g.dirty = false;
    undo_history_clear(g.undo);
    undo_history_refresh();   // B9: offenes Verlaufs-Fenster zeigt keine alte Karte
    g.objects = nullptr;
    g.map_root = JsonValue{};
    g.map_disk_present = false;
    g.map_disk_text.clear();
    g.terrain_error.clear();
    g.terrain_warning.clear();
    g.terrain_memory_error = false;
    g.terrain_field_warning = false;
    g.atmosphere_warning = false;
    g.terrain->clear();
    g.renderer->clear_terrain();
    scan_maps();
    rebuild_map_menu();
    if (!g.map_files.empty()) load_map(0, true);
    sync_object_list();
    sync_property_fields();
    update_title();
}

// ============================================================================
//  Etappe 17d: Event-Editor
//
//  Eigenes modusloses Win32-Fenster (Klasse "RuneEditorEventDlg") parallel zum
//  Editor. Es arbeitet direkt auf g.map_root["events"]; gespeichert wird mit
//  Strg+S im Hauptfenster. Befehle werden als Baum mit Dann-/Sonst-Zweigen
//  angezeigt; das Formular unten bearbeitet genau einen Befehl.
// ============================================================================
enum {
    IDEV_LIST     = 5001,
    IDEV_NEW      = 5002,
    IDEV_DEL      = 5003,
    IDEV_DUP      = 5004,
    IDEV_CLOSE    = 5005,
    IDEV_ID       = 5010,
    IDEV_NAME     = 5011,
    IDEV_X        = 5012,
    IDEV_Z        = 5013,
    IDEV_RADIUS   = 5014,
    IDEV_TRIGGER  = 5015,
    IDEV_APPLY_EV = 5016,
    IDEV_CMDS     = 5020,
    IDEV_CETYPE   = 5021,
    IDEV_INSERT   = 5022,
    IDEV_APPLYCMD = 5023,
    IDEV_DELCMD   = 5024,
    IDEV_UP       = 5025,
    IDEV_DOWN     = 5026,
    IDEV_CE_NAME  = 5030,
    IDEV_CE_VAL1  = 5031,
    IDEV_CE_VAL2  = 5032,
    IDEV_CE_VAL3  = 5033,
    IDEV_CE_TEXT  = 5034,
    IDEV_CE_OP    = 5035,
    IDEV_CE_BOOL  = 5036,
    IDEV_CE_SOURCE = 5037,   // Etappe 20d: Quelle des Operanden (variable)
    IDEV_L_NAME   = 5040,
    IDEV_L_VAL1   = 5041,
    IDEV_L_VAL2   = 5042,
    IDEV_L_VAL3   = 5043,
    IDEV_L_TEXT   = 5044,
    IDEV_L_INSERT = 5045,
    // Etappe 18g: Event-Seiten (RPG-Maker-XP-Feature)
    IDEV_PAGES     = 5046,
    IDEV_NEWPAGE   = 5047,
    IDEV_DELPAGE   = 5048,
    IDEV_APPLY_PAGE = 5049,
    IDEV_CSWITCH   = 5050,   // Bedingung: Schalter-Name
    IDEV_CSWVAL    = 5051,   // Bedingung: Schalter an/aus
    IDEV_CVAR      = 5052,   // Bedingung: Variablen-Name
    IDEV_CVOP      = 5053,   // Bedingung: Vergleichsoperator
    IDEV_CVVAL     = 5054,   // Bedingung: Variablenwert
    // Etappe 19d: Self-Switch-Bedingung der Seite (Buchstabe + an/aus)
    IDEV_CSELF     = 5055,
    IDEV_CSELFVAL  = 5056,
    IDEV_XP_PICK   = 5057,   // Etappe 44: XP-Befehlsauswahl öffnen
    IDEV_CTX_EDIT  = 5060,   // Etappe 45: Kontextmenü Befehl bearbeiten
    IDEV_CTX_DEL   = 5061,   // Etappe 45: Kontextmenü Befehl löschen
    IDEV_CTX_INS   = 5062,   // Etappe 45: Kontextmenü Befehl einfügen
    IDEV_CTX_COPY  = 5063,   // B4: Befehl kopieren
    IDEV_CTX_PASTE = 5064,   // B4: Befehl aus Zwischenablage einfügen
    IDEV_CMD_SEARCH = 5065,  // B4: Befehlsliste durchsuchen/filtern
    IDEV_CTX_SELECTALL = 5066, // B4: gesamte Befehlsliste auswählen
};

// Pfade statt langlebiger Zeiger: jede Strukturänderung löst die Referenz auf
// der vorbereiteten Event-Kopie neu auf.
struct EventCmdRef {
    EventCommandPath path;
    int index = -1;
    int depth = 0;
    bool header = false;
    bool insertable = true;
    std::string label;
};

struct EventDlgState {
    HWND win = nullptr;
    EventViewState view;
    HWND list_events = nullptr;
    HWND list_cmds = nullptr;
    HWND ed_cmd_search = nullptr;   // B4: Suchfeld über der Befehlsliste
    std::string cmd_search;         // B4: aktiver Filter (leer = aus)
    bool cmd_drag_potential = false; // B4: Linksklick auf einen ausgewählten Befehl
    bool cmd_dragging = false;       // B4: Drag-Schwelle überschritten
    POINT cmd_drag_start{0, 0};      // B4: Startpunkt des Ziehens (Client-Koord.)
    HWND ed_id = nullptr;
    HWND ed_name = nullptr;
    HWND ed_x = nullptr;
    HWND ed_z = nullptr;
    HWND ed_radius = nullptr;
    HWND cb_trigger = nullptr;
    HWND cb_ce_type = nullptr;
    HWND ed_ce_name = nullptr;
    HWND ed_ce_val1 = nullptr;
    HWND ed_ce_val2 = nullptr;
    HWND ed_ce_val3 = nullptr;
    HWND ed_ce_text = nullptr;
    HWND cb_ce_op = nullptr;
    HWND cb_ce_bool = nullptr;
    HWND cb_ce_source = nullptr;   // Etappe 20d: const/variable/random/item/self
    HWND lbl_name = nullptr;
    HWND lbl_val1 = nullptr;
    HWND lbl_val2 = nullptr;
    HWND lbl_val3 = nullptr;
    HWND lbl_text = nullptr;
    HWND lbl_insert = nullptr;
    HWND lbl_status = nullptr;
    HWND list_pages = nullptr;
    HWND ed_cswitch = nullptr;
    HWND cb_cswval = nullptr;
    HWND ed_cvar = nullptr;
    HWND cb_cvop = nullptr;
    HWND ed_cvval = nullptr;
    HWND cb_cself = nullptr;
    HWND cb_cselfval = nullptr;
    int sel_event = -1;
    int sel_page = -1;
    int sel_cmd = -1;
    std::vector<EventCmdRef> refs;
    EventForm event_before;
    EventPageForm page_before;
    EventCommandForm command_before;
    bool event_active = false, page_active = false, command_active = false;
    bool event_editable[4] = {};
    bool page_editable[3] = {};
    bool command_editable[5] = {};
    bool syncing = false;
    bool select_queued[3] = {};
    bool select_delayed[3] = {};
};

static EventDlgState g_ev;

struct EventSyncGuard {
    bool previous;
    EventSyncGuard() : previous(g_ev.syncing) { g_ev.syncing = true; }
    ~EventSyncGuard() { g_ev.syncing = previous; }
};

// Etappe 18f: Befehlstypen mit Kategorien (Enum und JSON-Namen im Modell).
const wchar_t* const EV_TYPE_LABELS[ET_COUNT] = {
    L"[Nachricht] Text", L"[Nachricht] Wahlmöglichkeiten", L"[Nachricht] Log",
    L"[Steuerung] Warte", L"[Steuerung] Schalter setzen",
    L"[Steuerung] Schalter umschalten", L"[Steuerung] Variable",
    L"[Steuerung] Wenn Schalter", L"[Steuerung] Wenn Variable",
    L"[Steuerung] Script",
    L"[Spieler] Teleport", L"[Spieler] Spieler bewegen", L"[Spieler] Heilen",
    L"[Welt] Wetter", L"[Welt] Effekt", L"[Welt] Sound",
    L"[Party] Item geben/nehmen", L"[Party] Gold +/-",
    L"[Spiel] Spiel speichern", L"[Spiel] Spiel laden",
    L"[Steuerung] Self-Switch", L"[Steuerung] Wenn Self-Switch",
    L"[Welt] Bild aus-/einblenden",
    L"[Bewegung] Bewegungsroute",
    L"[Steuerung] Zahleneingabe",
    L"[Kampf] Kampf starten",
    // Etappe 20c: Ablauf-Steuerung (XP 112/113/115/116/118/119/105/104).
    L"[Ablauf] Schleife", L"[Ablauf] Schleife verlassen",
    L"[Ablauf] Marke", L"[Ablauf] Sprung zu Marke",
    L"[Ablauf] Event beenden", L"[Ablauf] Event löschen",
    L"[Steuerung] Tasteneingabe",
    L"[Nachricht] Fenster-Optionen",
    L"[Ablauf] Gemeinsames Event",
    L"[Verzweigung] Wenn Gold", L"[Verzweigung] Wenn Item",
    L"[Verzweigung] Wenn Script",
    L"[Verzweigung] Wenn Actor", L"[Verzweigung] Wenn Taste",
    L"[System] Speichern erlauben", L"[System] Menü erlauben",
    L"[System] Zufallskämpfe erlauben",
    L"[System] Timer",
    L"[Party] HP ändern", L"[Party] SP ändern", L"[Party] EXP ändern",
    L"[Party] Stufe ändern",
    // Etappe 20d: Mitgliederliste ändern (XP 129).
    L"[Party] Mitglieder ändern",
    // Etappe 20e: Laden (XP 302).
    L"[Party] Laden",
    // Etappe 20e: Namenseingabe (XP 303).
    L"[Party] Name eingeben",
    // Etappe 20f: Bildschirmton und Blitz (XP 223/224).
    L"[Bild] Bildschirmton", L"[Bild] Blitz",
    // Etappe 20f: Menü öffnen (XP 351).
    L"[System] Menü öffnen",
    // Etappe 20f: Ergebnis-Abfrage (XP 601–603).
    L"[Kampf] Wenn Ergebnis",
    // Etappe 20f: Bildschirmwackeln (XP 225).
    L"[Bild] Wackeln",
    // Etappe 20f: Bildschirm-Bilder (XP 231–235).
    L"[Bild] Bild zeigen", L"[Bild] Bild bewegen", L"[Bild] Bild drehen",
    L"[Bild] Bild tönen", L"[Bild] Bild löschen",
    // Etappe 21: Musik und Hintergrundklang aus Dateien (XP 241/242/245/246).
    L"[Ton] Musik abspielen", L"[Ton] Musik ausblenden",
    L"[Ton] Hintergrundklang", L"[Ton] Hintergrundklang ausblenden",
    // Etappe 23: Musik sichern/merken (XP 243/244/247/248).
    L"[Ton] Musik merken", L"[Ton] Musik zurückholen",
    L"[Ton] Musik + Hintergrundklang merken", L"[Ton] Musik + Hintergrundklang zurückholen",
    // Etappe 24: Helden-Zustand und Werte (XP 313/317/320).
    L"[Party] Zustand ändern", L"[Party] Parameter ändern", L"[Party] Held umbenennen",
    L"[Party] Fertigkeit ändern",
    // Etappe 48: die 30 neu an die Engine angebundenen XP-Befehle.
    L"[Verzweigung] Bedingung (XP)", L"[Party] Waffenbestand", L"[Party] Rüstungsbestand",
    L"[System] Windowskin", L"[Ton] Kampf-BGM", L"[Ton] Kampf-Ende-ME",
    L"[Bewegung] Karte scrollen", L"[Welt] Karten-Einstellungen", L"[Welt] Nebelfarbe",
    L"[Welt] Nebeldeckkraft", L"[Bild] Animation zeigen", L"[Spieler] Transparenz",
    L"[Bewegung] Auf Routen warten", L"[Bild] Übergang vorbereiten", L"[Ton] SE stoppen",
    L"[Party] Ausrüstung wechseln", L"[Party] Klasse wechseln", L"[Party] Grafik wechseln",
    L"[Kampf] Gegner-HP", L"[Kampf] Gegner-SP", L"[Kampf] Gegner-Zustand",
    L"[Kampf] Gegner heilen", L"[Kampf] Gegner sichtbar", L"[Kampf] Gegner verwandeln",
    L"[Kampf] Kampfanimation", L"[Kampf] Schaden zufügen", L"[Kampf] Aktion erzwingen",
    L"[Kampf] Kampf abbrechen", L"[System] Game Over", L"[System] Zum Titel",
    L"[Bewegung] Event positionieren"
};
const wchar_t* const EV_TRIGGERS[4] = { L"action", L"touch", L"auto", L"parallel" };
const wchar_t* const EV_OPS[6] = { L"==", L"!=", L"<", L"<=", L">", L">=" };
// Etappe 20d: eigene Operationen für `variable` (XP 122). Das Operator-Combo
// trägt je Befehlstyp ein anderes Vokabular; umgeschaltet wird in
// ev_op_combo_mode() nur bei Bedarf, damit die Auswahl erhalten bleibt.
const wchar_t* const EV_VAR_OPS[6] = { L"set", L"add", L"sub", L"mul", L"div", L"mod" };
// Quellen des Operanden (XP 122); Heldenwerte bieten nur const/variable.
// A7: dazu Held, Gegner, Figur und Spielzähler (MapCheck::VARIABLE_QUELLEN).
const wchar_t* const EV_SOURCES[9] = { L"const", L"variable", L"random", L"item", L"self",
                                      L"actor", L"enemy", L"character", L"other" };
const wchar_t* const EV_ACTOR_SOURCES[2] = { L"const", L"variable" };
bool g_ev_var_ops_mode = false;
int g_ev_source_mode = -1;

bool ev_source_combo_mode(bool actor_sources) {
    const int mode = actor_sources ? 1 : 0;
    if (g_ev_source_mode == mode && SendMessageW(g_ev.cb_ce_source, CB_GETCOUNT, 0, 0) > 0)
        return false;
    g_ev_source_mode = mode;
    SendMessageW(g_ev.cb_ce_source, CB_RESETCONTENT, 0, 0);
    if (actor_sources) {
        for (const wchar_t* q : EV_ACTOR_SOURCES)
            SendMessageW(g_ev.cb_ce_source, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(q));
    } else {
        for (const wchar_t* q : EV_SOURCES)
            SendMessageW(g_ev.cb_ce_source, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(q));
    }
    SendMessageW(g_ev.cb_ce_source, CB_SETCURSEL, 0, 0);
    return true;
}

void ev_op_combo_mode(bool var_ops) {
    if (!g_ev.cb_ce_op) return;
    if (g_ev_var_ops_mode == var_ops && SendMessageW(g_ev.cb_ce_op, CB_GETCOUNT, 0, 0) > 0) return;
    g_ev_var_ops_mode = var_ops;
    SendMessageW(g_ev.cb_ce_op, CB_RESETCONTENT, 0, 0);
    if (var_ops) {
        for (const wchar_t* o : EV_VAR_OPS)
            SendMessageW(g_ev.cb_ce_op, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(o));
    } else {
        for (const wchar_t* o : EV_OPS)
            SendMessageW(g_ev.cb_ce_op, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(o));
    }
    SendMessageW(g_ev.cb_ce_op, CB_SETCURSEL,
                 static_cast<WPARAM>(g_ev.command_before.op), 0);
}

std::string ev_num_str(double v, int prec = 2) {
    return editor_number_text(v, prec);
}

std::string ev_text(HWND h) { return control_text(h); }

void ev_set_text(HWND h, const std::string& s) {
    SetWindowTextW(h, utf8_to_wide(s).c_str());
}

std::string ev_str_of(const JsonValue& o, const char* key, const std::string& def = "") {
    const JsonValue* v = o.find(key);
    return (v && v->is_str()) ? v->str : def;
}

double ev_num_of(const JsonValue& o, const char* key, double def = 0.0) {
    const JsonValue* v = o.find(key);
    return (v && v->is_num()) ? v->number() : def;
}

bool ev_bool_of(const JsonValue& o, const char* key, bool def = false) {
    const JsonValue* v = o.find(key);
    return (v && v->type == JsonValue::Type::Bool) ? v->b : def;
}

// Lesen legt weder eine fehlende Liste an noch überschreibt es beschädigte
// Daten. Doppelte Root-Schlüssel sind wegen Ruby-Last-Wins nicht eindeutig.
JsonValue* ev_events() {
    if (!g.map_root.is_obj() || !event_unique(g.map_root, "events")) return nullptr;
    JsonValue* e = g.map_root.find("events");
    return e && e->is_arr() ? e : nullptr;
}

JsonValue* ev_selected_event() {
    JsonValue* events = ev_events();
    if (!events || g_ev.sel_event < 0 || static_cast<size_t>(g_ev.sel_event) >= events->arr.size()) return nullptr;
    return &events->arr[static_cast<size_t>(g_ev.sel_event)];
}

const JsonValue* ev_selected_commands() {
    const JsonValue* e = ev_selected_event();
    if (!e || g_ev.sel_page < 0) return nullptr;
    return event_commands_view(*e, static_cast<size_t>(g_ev.sel_page));
}

// Ein überlanges oder von Win32 nicht unverändert darstellbares Feld wird
// gesperrt. Seine Snapshot-Version wird beim Auslesen unverändert verwendet.
void ev_install_field(HWND control, const std::string& text, bool active, bool& editable) {
    ev_set_text(control, text);
    std::string returned;
    editable = active && control_text_strict(control, returned) && returned == text;
    if (active && !editable) SetWindowTextW(control, L"[nicht vollständig darstellbar – geschützt]");
    EnableWindow(control, editable ? TRUE : FALSE);
}

bool ev_read_field(HWND control, bool editable, std::string& value) {
    return !editable || control_text_strict(control, value);
}

std::string ev_cmd_label(const JsonValue& c) {
    const std::string type = ev_str_of(c, "cmd");
    if (type == "text") {
        const JsonValue* lines = c.find("lines");
        std::string first;
        int n = 0;
        if (lines && lines->is_arr()) {
            n = static_cast<int>(lines->arr.size());
            if (n > 0) first = lines->arr[0].str;
        }
        std::string s = "Text: \"" + first + "\"";
        if (n > 1) s += " (+" + std::to_string(n - 1) + ")";
        return s;
    }
    if (type == "wait") return "Warte " + ev_num_str(ev_num_of(c, "seconds"), 2) + " s";
    if (type == "switch") {
        return std::string("Schalter \"") + ev_str_of(c, "name") + "\" = " +
               (ev_bool_of(c, "value") ? "an" : "aus");
    }
    if (type == "variable") {
        const JsonValue* add = c.find("add");
        if (add && (add->is_num())) {
            return "Variable \"" + ev_str_of(c, "name") + "\" += " + ev_num_str(add->number(), 2);
        }
        return "Variable \"" + ev_str_of(c, "name") + "\" = " +
               ev_num_str(ev_num_of(c, "value"), 2);
    }
    if (type == "if_switch") {
        return "Wenn Schalter \"" + ev_str_of(c, "name") + "\" = " +
               (ev_bool_of(c, "value") ? "an" : "aus");
    }
    if (type == "if_variable") {
        return "Wenn \"" + ev_str_of(c, "name") + "\" " + ev_str_of(c, "op", "==") + " " +
               ev_num_str(ev_num_of(c, "value"), 2);
    }
    if (type == "self_switch") {
        return "Self-Switch " + ev_str_of(c, "letter") + " = " +
               (ev_bool_of(c, "value") ? "an" : "aus");
    }
    if (type == "if_self_switch") {
        return "Wenn Self-Switch " + ev_str_of(c, "letter") + " = " +
               (ev_bool_of(c, "value") ? "an" : "aus");
    }
    if (type == "fade") {
        const bool ein = ev_str_of(c, "direction", "aus") == "ein";
        return std::string(ein ? "Bild einblenden (" : "Bild ausblenden (") +
               ev_num_str(ev_num_of(c, "seconds"), 2) + " s)";
    }
    if (type == "move_route") {
        const JsonValue* steps = c.find("steps");
        const int n = (steps && steps->is_arr())
                          ? static_cast<int>(steps->arr.size()) : 0;
        return "Bewegungsroute: " + ev_str_of(c, "target") + " (" +
               std::to_string(n) + (n == 1 ? " Schritt" : " Schritte") +
               (ev_bool_of(c, "repeat") ? ", wiederholend)" : ")");
    }
    if (type == "input_number") {
        return "Zahleneingabe -> " + ev_str_of(c, "name") + " (" +
               ev_num_str(ev_num_of(c, "digits", 1.0), 0) + " Ziffern)";
    }
    if (type == "battle") {
        return std::string("Kampf: ") + ev_str_of(c, "name") +
               (ev_bool_of(c, "can_escape", true) ? "" : " (keine Flucht)");
    }
    if (type == "teleport") {
        return "Teleport nach (" + ev_num_str(ev_num_of(c, "x"), 1) + ", " +
               ev_num_str(ev_num_of(c, "z"), 1) + ")";
    }
    if (type == "log") return "Log: " + ev_str_of(c, "text");
    if (type == "sound") {
        return "Sound \"" + ev_str_of(c, "name") + "\" " +
               ev_num_str(ev_num_of(c, "volume", 1.0), 2);
    }
    // Etappe 21: BGM/BGS aus Dateien (XP 241/242/245/246).
    if (type == "play_bgm" || type == "play_bgs") {
        return std::string(type == "play_bgm" ? "Musik \"" : "Hintergrundklang \"") +
               ev_str_of(c, "name") + "\" (" +
               ev_num_str(ev_num_of(c, "volume", 100.0), 0) + " %, Pitch " +
               ev_num_str(ev_num_of(c, "pitch", 100.0), 0) + " %)";
    }
    if (type == "fadeout_bgm" || type == "fadeout_bgs") {
        return std::string(type == "fadeout_bgm" ? "Musik ausblenden (" : "Hintergrundklang ausblenden (") +
               ev_num_str(ev_num_of(c, "seconds", 1.0), 2) + " s)";
    }
    // Etappe 23: Musik sichern/merken (XP 243/244/247/248) - ohne Felder.
    if (type == "save_bgm") return "Musik merken";
    if (type == "resume_bgm") return "Musik zurückholen";
    if (type == "memorize_audio") return "Musik + Hintergrundklang merken";
    if (type == "restore_audio") return "Musik + Hintergrundklang zurückholen";
    // Etappe 24: Zustand/Werte von Helden (XP 313/317/320).
    if (type == "state") {
        const std::string ziel = ev_str_of(c, "actor", "alle");
        const std::string modus = ev_str_of(c, "mode", "add");
        return std::string(modus == "remove" ? "Zustand entfernen: " : "Zustand: ") +
               ev_str_of(c, "name") + " (" + (ziel.empty() ? std::string("alle") : ziel) + ")";
    }
    if (type == "actor_param") {
        const std::string ziel = ev_str_of(c, "actor", "alle");
        return "Parameter " + ev_str_of(c, "param") + " " +
               (ziel.empty() ? std::string("alle") : ziel) + " " +
               ev_num_str(ev_num_of(c, "amount"), 0);
    }
    if (type == "actor_name")
        return "Held " + ev_str_of(c, "actor") + " heißt jetzt " + ev_str_of(c, "name");
    if (type == "actor_skill") {
        const std::string modus = ev_str_of(c, "mode", "add");
        return std::string(modus == "remove" ? "Fertigkeit vergessen: " : "Fertigkeit lernen: ") +
               ev_str_of(c, "name") + " (" + ev_str_of(c, "actor", "alle") + ")";
    }
    if (type == "effect") {
        return "Effekt \"" + ev_str_of(c, "name", "burst") + "\"";
    }
    if (type == "script") {
        return "Script \"" + ev_str_of(c, "name") + "\"";
    }
    if (type == "item") {
        const JsonValue* take = c.find("take");
        if (take && take->is_num()) {
            return "Item \"" + ev_str_of(c, "name") + "\" -" + ev_num_str(take->number(), 0);
        }
        return "Item \"" + ev_str_of(c, "name") + "\" +" +
               ev_num_str(ev_num_of(c, "count", 1.0), 0);
    }
    if (type == "gold") {
        const double amount = ev_num_of(c, "amount");
        const std::string sign = (amount >= 0) ? "+" : "";
        return "Gold " + sign + ev_num_str(amount, 0);
    }
    if (type == "heal") {
        const JsonValue* amt = c.find("amount");
        return amt ? "Heilen +" + ev_num_str(amt->number(), 0) : "Heilen (voll)";
    }
    if (type == "choices") {
        const JsonValue* opts = c.find("options");
        std::string s = "Wahl: ";
        if (opts && opts->is_arr()) {
            for (size_t i = 0; i < opts->arr.size(); ++i) {
                if (i) s += " / ";
                s += opts->arr[i].str;
            }
        }
        return s;
    }
    if (type == "toggle_switch") {
        return "Schalter \"" + ev_str_of(c, "name") + "\" umschalten";
    }
    if (type == "move_player") {
        const bool rel = ev_bool_of(c, "relative");
        return std::string("Spieler bewegen ") + (rel ? "relativ (" : "nach (") +
               ev_num_str(ev_num_of(c, "x"), 1) + ", " +
               ev_num_str(ev_num_of(c, "z"), 1) + ")";
    }
    if (type == "weather") {
        return "Wetter \"" + ev_str_of(c, "name", "kein") + "\" (Stärke " +
               ev_num_str(ev_num_of(c, "intensity", 1.0), 2) + ")";
    }
    if (type == "loop") {
        const JsonValue* body = c.find("commands");
        const int n = (body && body->is_arr()) ? static_cast<int>(body->arr.size()) : 0;
        return "Schleife (" + std::to_string(n) + (n == 1 ? " Befehl)" : " Befehle)");
    }
    if (type == "break") return "Schleife verlassen";
    if (type == "common_event") return "Gemeinsames Event \"" + ev_str_of(c, "name") + "\"";
    if (type == "if_gold") {
        return "Wenn Gold " + ev_str_of(c, "op", "==") + " " + ev_num_str(ev_num_of(c, "value"), 0);
    }
    if (type == "if_item") {
        return "Wenn Item \"" + ev_str_of(c, "name") + "\" " + ev_str_of(c, "op", "==") + " " +
               ev_num_str(ev_num_of(c, "value", 1.0), 0);
    }
    if (type == "if_script") return "Wenn Script: " + ev_str_of(c, "code");
    if (type == "if_actor") return "Wenn Actor: " + ev_str_of(c, "name");
    if (type == "if_button") return "Wenn Taste: " + ev_str_of(c, "name");
    if (type == "actor_hp" || type == "actor_sp" || type == "actor_exp" ||
        type == "actor_level") {
        const std::string ziel = ev_str_of(c, "target", "alle");
        const std::string was = type == "actor_hp"  ? "HP"
                              : type == "actor_sp"  ? "SP"
                              : type == "actor_exp" ? "EXP"
                                                    : "Stufe";
        return was + " " + (ziel.empty() ? std::string("alle") : ziel) + " " +
               ev_num_str(ev_num_of(c, "amount"), 0);
    }
    if (type == "menu") return "Menü öffnen";
    if (type == "show_picture")
        return "Bild " + ev_num_str(ev_num_of(c, "number", 1.0), 1) + ": " +
               ev_str_of(c, "name", "?");
    if (type == "move_picture")
        return "Bild " + ev_num_str(ev_num_of(c, "number", 1.0), 1) + " bewegen (" +
               ev_num_str(ev_num_of(c, "frames", 40.0), 0) + " Frames)";
    if (type == "rotate_picture")
        return "Bild " + ev_num_str(ev_num_of(c, "number", 1.0), 1) + " drehen (" +
               ev_num_str(ev_num_of(c, "speed", 0.0), 0) + "°/Frame)";
    if (type == "tint_picture")
        return "Bild " + ev_num_str(ev_num_of(c, "number", 1.0), 1) + " tönen";
    if (type == "erase_picture")
        return "Bild " + ev_num_str(ev_num_of(c, "number", 1.0), 1) + " löschen";
    if (type == "shake")
        return "Bildschirmwackeln " + ev_num_str(ev_num_of(c, "power", 5.0), 0) + "/" +
               ev_num_str(ev_num_of(c, "speed", 5.0), 0) + " (" +
               ev_num_str(ev_num_of(c, "frames", 40.0), 0) + " Frames)";
    if (type == "if_battle_result")
        return "Wenn Kampf " + ev_str_of(c, "result", "sieg");
    if (type == "screen_tone") {
        auto zahl = [&](const char* key) {
            const JsonValue* v = c.find(key);
            return ev_num_str(v && v->is_num() ? v->number() : 0.0, 0);
        };
        return "Bildschirmton " + zahl("r") + "," + zahl("g") + "," + zahl("b") +
               "," + zahl("gray") + " (" + ev_num_str(ev_num_of(c, "frames"), 0) + " Frames)";
    }
    if (type == "flash") {
        return "Blitz " + ev_str_of(c, "color", "weiss") + " (" +
               ev_num_str(ev_num_of(c, "strength", 255.0), 0) + ", " +
               ev_num_str(ev_num_of(c, "frames", 20.0), 0) + " Frames)";
    }
    if (type == "name_input") {
        const std::string held = ev_str_of(c, "actor");
        return "Name eingeben: " + (held.empty() ? std::string("(kein Held)") : held);
    }
    if (type == "shop") {
        const JsonValue* waren = c.find("goods");
        const int n = (waren && waren->is_arr()) ? static_cast<int>(waren->arr.size()) : 0;
        return "Laden (" + std::to_string(n) + (n == 1 ? " Ware)" : " Waren)");
    }
    if (type == "party_member") {
        const std::string modus = ev_str_of(c, "mode", "add");
        return std::string(modus == "remove" ? "Mitglied entfernen: " : "Mitglied aufnehmen: ") +
               ev_str_of(c, "name");
    }
    if (type == "timer") {
        const std::string modus = ev_str_of(c, "mode", "start");
        if (modus == "stop") return "Timer stoppen";
        return "Timer starten (" + ev_num_str(ev_num_of(c, "seconds"), 0) + " s)";
    }
    if (type == "save_access" || type == "menu_access" || type == "encounter_access") {
        const char* was = type == "save_access" ? "Speichern"
                        : type == "menu_access" ? "Menü" : "Zufallskämpfe";
        return std::string(was) + (ev_bool_of(c, "allowed", true) ? " erlaubt" : " gesperrt");
    }
    if (type == "label") return "Marke \"" + ev_str_of(c, "name") + "\"";
    if (type == "jump") return "Sprung zu Marke \"" + ev_str_of(c, "name") + "\"";
    if (type == "exit_event") return "Event beenden";
    if (type == "erase_event") return "Event löschen";
    if (type == "button_input") {
        const JsonValue* keys = c.find("keys");
        std::string s2 = "Tasteneingabe -> " + ev_str_of(c, "name") + " (";
        if (keys && keys->is_arr()) {
            for (size_t k = 0; k < keys->arr.size(); ++k) {
                if (k) s2 += ", ";
                s2 += keys->arr[k].str;
            }
        }
        return s2 + ")";
    }
    if (type == "text_options") {
        return "Fenster: " + ev_str_of(c, "position", "unten") +
               (ev_bool_of(c, "frame", true) ? ", Rahmen" : ", ohne Rahmen") +
               (ev_bool_of(c, "transparent", false) ? ", transparent" : "");
    }
    if (type == "save_game") return "Spiel speichern (Slot " + ev_num_str(ev_num_of(c, "slot", 1.0), 0) + ")";
    if (type == "load_game") return "Spiel laden (Slot " + ev_num_str(ev_num_of(c, "slot", 1.0), 0) + ")";
    return type;
}

// Etappe 46: Leere Zweige bekommen eine sichtbare, anklickbare Leer-Zeile.
// Doppelklick darauf (oder auf die Kopfzeile) fügt in genau diesen Zweig ein —
// wie in XP, statt das leere Inline-Feld bzw. die Befehlstyp-Combo zu nutzen.
static void ev_flatten_empty(const EventCommandPath& path, int depth) {
    EventCmdRef r;
    r.path = path; r.index = -1; r.depth = depth;
    r.header = true; r.insertable = true;
    r.label = "(leer - hier einfuegen)";
    g_ev.refs.push_back(std::move(r));
}

// Keine Zweige beim Anzeigen anlegen. Auch leere oder fehlende Zweige bekommen
// eine auswählbare Kopfzeile; ihr Array entsteht erst bei gültigem Einfügen.
void ev_flatten(const JsonValue& list, int depth, const EventCommandPath& path) {
    if (depth > 128) {
        EventCmdRef r; r.path = path; r.depth = depth; r.header = true; r.insertable = false;
        r.label = "[weitere Ebenen nicht angezeigt]";
        g_ev.refs.push_back(std::move(r));
        return;
    }
    for (size_t i = 0; i < list.arr.size(); ++i) {
        const JsonValue& c = list.arr[i];
        EventCmdRef r;
        r.path = path; r.index = static_cast<int>(i); r.depth = depth;
        r.label = c.is_obj() ? ev_cmd_label(c) : "[ungültiger Befehl]";
        if (r.label.empty()) r.label = "[unbekannter Befehl]";
        g_ev.refs.push_back(std::move(r));
        if (!c.is_obj() || !event_unique(c, "cmd")) continue;
        const std::string type = ev_str_of(c, "cmd");
        if (type == "choices") {
            const JsonValue* opts = event_unique(c, "options") ? c.find("options") : nullptr;
            if (!opts || !opts->is_arr()) continue;
            const bool unique = event_unique(c, "branches");
            const JsonValue* branches = unique ? c.find("branches") : nullptr;
            for (size_t oi = 0; oi < opts->arr.size(); ++oi) {
                const JsonValue* br = branches && branches->is_arr() && oi < branches->arr.size()
                                          ? &branches->arr[oi] : nullptr;
                EventCmdRef h; h.path = path; h.path.push_back({i, "branches", oi});
                h.depth = depth + 1; h.header = true;
                h.insertable = unique && (!branches || branches->is_arr()) && (!br || br->is_arr());
                h.label = "Wenn [" + event_string_view(&opts->arr[oi], "[leer]") + "]:";
                if (!h.insertable) h.label += " [ungültig/mehrfach]";
                else if (!br) h.label += " [fehlt]";
                const EventCommandPath child_path = h.path;
                const bool ins = h.insertable;
                g_ev.refs.push_back(std::move(h));
                if (br && br->is_arr() && unique) ev_flatten(*br, depth + 2, child_path);
                if (ins && (!br || !br->is_arr() || br->arr.empty())) ev_flatten_empty(child_path, depth + 2);
            }
            // Z5: "Wenn Abbruch:"-Kopfzeile (XP 403), sobald cancel auf
            // "verzweigung" steht - sonst ist der Zweig inaktiv und wird
            // auch nicht angezeigt (Daten bleiben erhalten).
            const JsonValue* cx = event_unique(c, "cancel") ? c.find("cancel") : nullptr;
            const bool cancel_verz = cx && ((cx->is_str() && cx->str == "verzweigung") ||
                                            (cx->type == JsonValue::Type::Bool && cx->b));
            if (cancel_verz) {
                const bool cb_unique = event_unique(c, "cancel_branch");
                const JsonValue* cb = cb_unique ? c.find("cancel_branch") : nullptr;
                EventCmdRef h; h.path = path; h.path.push_back({i, "cancel_branch", 0});
                h.depth = depth + 1; h.header = true;
                h.insertable = cb_unique && (!cb || cb->is_arr());
                h.label = "Wenn Abbruch:";
                if (!h.insertable) h.label += " [ungültig/mehrfach]";
                else if (!cb) h.label += " [fehlt]";
                const EventCommandPath child_path = h.path;
                const bool ins = h.insertable;
                g_ev.refs.push_back(std::move(h));
                if (cb && cb->is_arr() && cb_unique) ev_flatten(*cb, depth + 2, child_path);
                if (ins && (!cb || !cb->is_arr() || cb->arr.empty())) ev_flatten_empty(child_path, depth + 2);
            }
            continue;
        }
        // Etappe 20c: Schleifenkörper als eigener Einfügepunkt (XP 112/413).
        if (type == "loop") {
            const bool unique = event_unique(c, "commands");
            const JsonValue* body = unique ? c.find("commands") : nullptr;
            EventCmdRef h; h.path = path; h.path.push_back({i, "commands", 0});
            h.depth = depth + 1; h.header = true;
            h.insertable = unique && (!body || body->is_arr());
            h.label = "Schleife:";
            if (!h.insertable) h.label += " [ungültig/mehrfach]";
            else if (!body) h.label += " [fehlt]";
            const EventCommandPath child_path = h.path;
            const bool ins = h.insertable;
            g_ev.refs.push_back(std::move(h));
            if (body && body->is_arr() && unique) ev_flatten(*body, depth + 2, child_path);
            if (ins && (!body || !body->is_arr() || body->arr.empty())) ev_flatten_empty(child_path, depth + 2);
            continue;
        }
        // B4: gemeinsame Regel wie Issue-Scan und Pfadauflösung - auch
        // if_actor/if_button/if_battle_result/conditional_branch bekommen
        // Dann-/Sonst-Einfügepunkte im Baum.
        if (!event_cmd_has_branches(type)) continue;
        for (const char* key : {"then", "else"}) {
            const bool unique = event_unique(c, key);
            const JsonValue* branch = unique ? c.find(key) : nullptr;
            EventCmdRef h; h.path = path; h.path.push_back({i, key, 0});
            h.depth = depth + 1; h.header = true;
            h.insertable = unique && (!branch || branch->is_arr());
            h.label = std::string(key) == "then" ? "Dann:" : "Sonst:";
            if (!h.insertable) h.label += " [ungültig/mehrfach]";
            else if (!branch) h.label += " [fehlt]";
            const EventCommandPath child_path = h.path;
            const bool ins = h.insertable;
            g_ev.refs.push_back(std::move(h));
            if (branch && branch->is_arr() && unique) ev_flatten(*branch, depth + 2, child_path);
            if (ins && (!branch || !branch->is_arr() || branch->arr.empty())) ev_flatten_empty(child_path, depth + 2);
        }
    }
}

void ev_refresh_events() {
    if (!g_ev.list_events) return;
    EventSyncGuard sync;
    SendMessageW(g_ev.list_events, LB_RESETCONTENT, 0, 0);
    JsonValue* events = ev_events();
    const bool root_ok = g.map_root.is_obj() && event_unique(g.map_root, "events") &&
                         (!g.map_root.find("events") || events);
    EnableWindow(GetDlgItem(g_ev.win, IDEV_NEW), root_ok ? TRUE : FALSE);
    if (!events) {
        g_ev.sel_event = -1;
        if (!root_ok) {
            const int row = static_cast<int>(SendMessageW(g_ev.list_events, LB_ADDSTRING, 0,
                reinterpret_cast<LPARAM>(L"[events ungültig oder mehrfach – extern prüfen]")));
            SendMessageW(g_ev.list_events, LB_SETITEMDATA, row, static_cast<LPARAM>(-1));
        }
        EnableWindow(GetDlgItem(g_ev.win, IDEV_DEL), FALSE);
        EnableWindow(GetDlgItem(g_ev.win, IDEV_DUP), FALSE);
        return;
    }
    for (size_t i = 0; i < events->arr.size(); ++i) {
        const JsonValue& e = events->arr[i];
        std::string line;
        if (!e.is_obj()) line = "[ungültiger Event-Eintrag]";
        else {
            const JsonValue* id = e.find("id");
            const std::string id_s = id && id->is_str() ? event_string_view(id, "?") : event_number_view(id, "?");
            line = id_s + ". " + event_string_view(e.find("name"), "Event") + "  (" +
                   event_number_view(e.find("x"), "0") + " / " + event_number_view(e.find("z"), "0") + ")";
        }
        const std::wstring wide = utf8_to_wide(line);
        const int row = static_cast<int>(SendMessageW(g_ev.list_events, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wide.c_str())));
        SendMessageW(g_ev.list_events, LB_SETITEMDATA, row, static_cast<LPARAM>(i));
    }
    if (g_ev.sel_event < 0 || static_cast<size_t>(g_ev.sel_event) >= events->arr.size()) g_ev.sel_event = -1;
    SendMessageW(g_ev.list_events, LB_SETCURSEL, static_cast<WPARAM>(g_ev.sel_event), 0);
    EnableWindow(GetDlgItem(g_ev.win, IDEV_DEL), g_ev.sel_event >= 0 ? TRUE : FALSE);
    EnableWindow(GetDlgItem(g_ev.win, IDEV_DUP), g_ev.sel_event >= 0 && events->arr[g_ev.sel_event].is_obj() ? TRUE : FALSE);
}

void ev_refresh_fields() {
    EventSyncGuard sync;
    JsonValue* e = ev_selected_event();
    g_ev.event_active = e && e->is_obj();
    g_ev.event_before = g_ev.event_active ? event_form_read(*e) : EventForm{};
    std::string id;
    if (g_ev.event_active) {
        const JsonValue* v = e->find("id");
        id = v && v->is_str() ? event_string_view(v) : event_number_view(v);
    }
    ev_set_text(g_ev.ed_id, id);
    ev_install_field(g_ev.ed_name, g_ev.event_before.name, g_ev.event_active, g_ev.event_editable[0]);
    ev_install_field(g_ev.ed_x, g_ev.event_before.x, g_ev.event_active, g_ev.event_editable[1]);
    ev_install_field(g_ev.ed_z, g_ev.event_before.z, g_ev.event_active, g_ev.event_editable[2]);
    ev_install_field(g_ev.ed_radius, g_ev.event_before.radius, g_ev.event_active, g_ev.event_editable[3]);
    EnableWindow(GetDlgItem(g_ev.win, IDEV_APPLY_EV), g_ev.event_active ? TRUE : FALSE);
}

int ev_page_row_height();   // B4: Owner-Draw-Zeilenhöhe (Definition bei event_proc)

void ev_refresh_pages() {
    EventSyncGuard sync;
    SendMessageW(g_ev.list_pages, LB_RESETCONTENT, 0, 0);
    const JsonValue* e = ev_selected_event();
    const size_t count = e ? event_page_count(*e) : 0;
    if (!count) {
        g_ev.sel_page = -1;
        if (e && e->is_obj() && !event_unique(*e, "pages")) {
            const int row = static_cast<int>(SendMessageW(g_ev.list_pages, LB_ADDSTRING, 0,
                reinterpret_cast<LPARAM>(L"[pages mehrfach – extern prüfen]")));
            SendMessageW(g_ev.list_pages, LB_SETITEMDATA, row, static_cast<LPARAM>(-1));
        }
        EnableWindow(GetDlgItem(g_ev.win, IDEV_NEWPAGE), FALSE);
        EnableWindow(GetDlgItem(g_ev.win, IDEV_DELPAGE), FALSE);
        return;
    }
    if (g_ev.sel_page < 0 || static_cast<size_t>(g_ev.sel_page) >= count) g_ev.sel_page = 0;
    for (size_t i = 0; i < count; ++i) {
        // B4: lesbare Vorschau (Trigger + Bedingungen) liegt portabel in
        // event_page_preview und ist kopflos geprüft.
        const std::string line = event_page_preview(*e, i);
        const std::wstring wide = utf8_to_wide(line);
        const int row = static_cast<int>(SendMessageW(g_ev.list_pages, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wide.c_str())));
        SendMessageW(g_ev.list_pages, LB_SETITEMDATA, row, static_cast<LPARAM>(i));
    }
    // B4: Owner-Draw-Zeilenhöhe an die (ggf. DPI-skalierte) Schrift angleichen.
    SendMessageW(g_ev.list_pages, LB_SETITEMHEIGHT, 0, static_cast<LPARAM>(ev_page_row_height()));
    SendMessageW(g_ev.list_pages, LB_SETCURSEL, g_ev.sel_page, 0);
    EnableWindow(GetDlgItem(g_ev.win, IDEV_NEWPAGE), TRUE);
    EnableWindow(GetDlgItem(g_ev.win, IDEV_DELPAGE), count > 1 ? TRUE : FALSE);
}

void ev_refresh_page_fields() {
    EventSyncGuard sync;
    const JsonValue* e = ev_selected_event();
    g_ev.page_active = e && g_ev.sel_page >= 0 && event_page_view(*e, static_cast<size_t>(g_ev.sel_page));
    g_ev.page_before = g_ev.page_active ? event_page_form_read(*e, static_cast<size_t>(g_ev.sel_page)) : EventPageForm{};
    if (!g_ev.page_active) g_ev.page_before.trigger = -1;
    SendMessageW(g_ev.cb_trigger, CB_SETCURSEL, static_cast<WPARAM>(g_ev.page_before.trigger), 0);
    SendMessageW(g_ev.cb_cswval, CB_SETCURSEL, static_cast<WPARAM>(g_ev.page_before.switch_value), 0);
    SendMessageW(g_ev.cb_cvop, CB_SETCURSEL, static_cast<WPARAM>(g_ev.page_before.variable_op), 0);
    SendMessageW(g_ev.cb_cself, CB_SETCURSEL, static_cast<WPARAM>(g_ev.page_before.self_letter), 0);
    SendMessageW(g_ev.cb_cselfval, CB_SETCURSEL, static_cast<WPARAM>(g_ev.page_before.self_value), 0);
    ev_install_field(g_ev.ed_cswitch, g_ev.page_before.switch_name, g_ev.page_active, g_ev.page_editable[0]);
    ev_install_field(g_ev.ed_cvar, g_ev.page_before.variable_name, g_ev.page_active, g_ev.page_editable[1]);
    ev_install_field(g_ev.ed_cvval, g_ev.page_before.variable_value, g_ev.page_active, g_ev.page_editable[2]);
    for (HWND control : {g_ev.cb_trigger, g_ev.cb_cswval, g_ev.cb_cvop, g_ev.cb_cself, g_ev.cb_cselfval})
        EnableWindow(control, g_ev.page_active ? TRUE : FALSE);
    EnableWindow(GetDlgItem(g_ev.win, IDEV_APPLY_PAGE), g_ev.page_active ? TRUE : FALSE);
}

void ev_update_status() {
    if (!g_ev.lbl_status) return;
    bool protected_field = false;
    if (g_ev.event_active) for (bool editable : g_ev.event_editable) if (!editable) protected_field = true;
    if (g_ev.page_active) for (bool editable : g_ev.page_editable) if (!editable) protected_field = true;
    if (g_ev.command_active) for (bool editable : g_ev.command_editable) if (!editable) protected_field = true;
    const JsonValue* e = ev_selected_event();
    const wchar_t* status = protected_field ? L"Zu lange/nicht darstellbare Felder sind geschützt."
        : e && e->is_obj() && event_legacy_page(*e) ? L"Altformat: Seiten entstehen erst bei Bedarf."
        : L"Übernehmen, dann Karte im Hauptfenster speichern.";
    SetWindowTextW(g_ev.lbl_status, status);
}

// Formularfelder je Befehlstyp ein-/ausblenden und beschriften.
void ev_cmd_visibility(bool command_type_changed = false) {
    const int t = static_cast<int>(SendMessageW(g_ev.cb_ce_type, CB_GETCURSEL, 0, 0));
    auto show = [](HWND h, bool v) {
        if (!h) return;
        ShowWindow(h, v ? SW_SHOW : SW_HIDE);
        bool editable = g_ev.command_active;
        if (h == g_ev.ed_ce_name) editable &= g_ev.command_editable[0];
        if (h == g_ev.ed_ce_val1) editable &= g_ev.command_editable[1];
        if (h == g_ev.ed_ce_val2) editable &= g_ev.command_editable[2];
        if (h == g_ev.ed_ce_val3) editable &= g_ev.command_editable[3];
        if (h == g_ev.ed_ce_text) editable &= g_ev.command_editable[4];
        EnableWindow(h, v && editable ? TRUE : FALSE);
    };
    EnableWindow(g_ev.cb_ce_type, g_ev.command_active ? TRUE : FALSE);
    const bool has_name = event_command_uses_field(t, 0);
    const bool has_val1 = event_command_uses_field(t, 1);
    const bool has_val2 = event_command_uses_field(t, 2);
    const bool has_val3 = event_command_uses_field(t, 3);
    const bool is_text = event_command_uses_field(t, 4);
    const bool has_op = (t == ET_IF_VARIABLE || t == ET_IF_GOLD || t == ET_IF_ITEM ||
                         t == ET_VARIABLE);
    ev_op_combo_mode(t == ET_VARIABLE);
    const bool actor_value = t == ET_ACTOR_HP || t == ET_ACTOR_SP || t == ET_ACTOR_EXP ||
                             t == ET_ACTOR_LEVEL || t == ET_ACTOR_PARAM;
    const bool source_mode_changed = ev_source_combo_mode(actor_value);
    if (command_type_changed)
        SendMessageW(g_ev.cb_ce_source, CB_SETCURSEL, 0, 0);
    else if (source_mode_changed)
        SendMessageW(g_ev.cb_ce_source, CB_SETCURSEL,
                     static_cast<WPARAM>(t == g_ev.command_before.type ? g_ev.command_before.source : 0), 0);
    const bool has_bool = (t == ET_SWITCH || t == ET_IF_SWITCH ||
                          t == ET_SELF_SWITCH || t == ET_IF_SELF_SWITCH ||
                          t == ET_MOVE_ROUTE || t == ET_INPUT_NUMBER || t == ET_BATTLE ||
                          t == ET_TEXT_OPTIONS || t == ET_SAVE_ACCESS ||
                          t == ET_MENU_ACCESS || t == ET_ENCOUNTER_ACCESS);

    show(g_ev.lbl_name, has_name);
    show(g_ev.ed_ce_name, has_name);
    show(g_ev.lbl_val1, has_val1);
    show(g_ev.ed_ce_val1, has_val1);
    show(g_ev.lbl_val2, has_val2);
    show(g_ev.ed_ce_val2, has_val2);
    show(g_ev.lbl_val3, has_val3);
    show(g_ev.ed_ce_val3, has_val3);
    show(g_ev.cb_ce_op, has_op);
    const bool has_source = t == ET_VARIABLE || actor_value;
    show(g_ev.cb_ce_source, has_source);
    show(g_ev.cb_ce_bool, has_bool);
    const bool has_hint = t == ET_INPUT_NUMBER || t == ET_BATTLE || t == ET_FADE ||
                          t == ET_EFFECT || t == ET_WEATHER || t == ET_ITEM ||
                          t == ET_HEAL || t == ET_MOVE_PLAYER ||
                          t == ET_SELF_SWITCH || t == ET_IF_SELF_SWITCH ||
                          t == ET_LOOP || t == ET_BREAK || t == ET_EXIT_EVENT ||
                          t == ET_ERASE_EVENT || t == ET_TEXT_OPTIONS ||
                          t == ET_COMMON_EVENT || t == ET_IF_SCRIPT || t == ET_TIMER ||
                          t == ET_IF_ACTOR || t == ET_IF_BUTTON ||
                          t == ET_VARIABLE ||
                          t == ET_ACTOR_HP || t == ET_ACTOR_SP || t == ET_ACTOR_EXP ||
                          t == ET_ACTOR_LEVEL || t == ET_PARTY_MEMBER || t == ET_SHOP ||
                          t == ET_NAME_INPUT || t == ET_SCREEN_TONE || t == ET_FLASH ||
                          t == ET_MENU || t == ET_IF_BATTLE_RESULT || t == ET_SHAKE ||
                          t == ET_SHOW_PICTURE || t == ET_MOVE_PICTURE ||
                          t == ET_ROTATE_PICTURE || t == ET_TINT_PICTURE ||
                          t == ET_ERASE_PICTURE ||
                          t == ET_SAVE_ACCESS || t == ET_MENU_ACCESS ||
                          t == ET_ENCOUNTER_ACCESS ||
                          t == ET_SAVE_BGM || t == ET_RESUME_BGM ||
                          t == ET_MEMORIZE_AUDIO || t == ET_RESTORE_AUDIO ||
                          t == ET_STATE || t == ET_ACTOR_PARAM || t == ET_ACTOR_NAME || t == ET_ACTOR_SKILL;
    const int selected_source = static_cast<int>(SendMessageW(g_ev.cb_ce_source, CB_GETCURSEL, 0, 0));
    if (actor_value && selected_source == 1) {
        EnableWindow(t == ET_ACTOR_PARAM ? g_ev.ed_ce_val2 : g_ev.ed_ce_val1, FALSE);
    }
    const bool source_name = (t == ET_VARIABLE && (selected_source == 1 || selected_source == 3)) ||
                             (actor_value && selected_source == 1);
    show(g_ev.lbl_text, is_text || has_hint || source_name);
    show(g_ev.ed_ce_text, is_text || source_name);

    SetWindowTextW(g_ev.lbl_name, L"Name");
    SetWindowTextW(g_ev.lbl_val1, L"Wert");
    SetWindowTextW(g_ev.lbl_val2, L"Add");
    SetWindowTextW(g_ev.lbl_val3, L"Yaw (Radiant)");
    SetWindowTextW(g_ev.lbl_text, L"Zeilen (eine pro Zeile)");

    if (t == ET_SWITCH || t == ET_TOGGLE_SWITCH || t == ET_IF_SWITCH)
        SetWindowTextW(g_ev.lbl_name, L"Schalter");
    if (t == ET_SELF_SWITCH || t == ET_IF_SELF_SWITCH) {
        SetWindowTextW(g_ev.lbl_name, L"Self-Switch");
        SetWindowTextW(g_ev.lbl_text, L"Buchstabe A bis D; an/aus = Wert.");
    }
    if (t == ET_FADE) { SetWindowTextW(g_ev.lbl_name, L"Richtung");
                  SetWindowTextW(g_ev.lbl_val1, L"Sekunden");
                  SetWindowTextW(g_ev.lbl_text, L"Richtung: aus = dunkel, ein = hell."); }
    if (t == ET_MOVE_ROUTE) {
        SetWindowTextW(g_ev.lbl_name, L"Ziel");
        SetWindowTextW(g_ev.lbl_val1, L"Tempo m/s");
        SetWindowTextW(g_ev.lbl_val2, L"Warten (1/0)");
        // Etappe 19h.2: Schritte = XP-Vokabular (move_up, turn_left, wait,
        // XP-Codes 1..45, deutsche Kurznamen gehen weiter) - mover.rb-Kopf.
        SetWindowTextW(g_ev.lbl_val3, L"Parameter");
        SetWindowTextW(g_ev.lbl_text, L"Schritte pro Zeile; Ziel: NPC-Name/spieler; an = wiederholen.");
    }
    if (t == ET_INPUT_NUMBER) {
        // Etappe 19i: XP "Input Number Processing".
        SetWindowTextW(g_ev.lbl_name, L"Variable");
        SetWindowTextW(g_ev.lbl_val1, L"Ziffern (1-6)");
        SetWindowTextW(g_ev.lbl_val2, L"Startwert");
        SetWindowTextW(g_ev.lbl_text, L"Zahleneingabe: an/aus = Abbrechen erlaubt (Esc -> 0)");
    }
    if (t == ET_CHOICES) {
        // Z5: cancel (XP "When Cancel"): aus = Esc ignoriert (Default),
        // verzweigung = eigener Abbruch-Zweig, Nr = Esc wie diese Option.
        // (lbl_text "Optionen..." setzt weiter unten der Bestandsblock.)
        SetWindowTextW(g_ev.lbl_val1, L"Abbruch (aus/verzw./Nr)");
    }
    if (t == ET_BATTLE) {
        SetWindowTextW(g_ev.lbl_name, L"Truppen-ID");
        SetWindowTextW(g_ev.lbl_val2, L"Verlust (1/0)");
        SetWindowTextW(g_ev.lbl_text, L"an/aus = Flucht; Verlust 1 verhindert Game Over.");
    }
    if (t == ET_VARIABLE) { SetWindowTextW(g_ev.lbl_name, L"Variable");
                  SetWindowTextW(g_ev.lbl_val1, L"Wert");
                  SetWindowTextW(g_ev.lbl_val2, L"Add");
                  SetWindowTextW(g_ev.lbl_text, L"Leerer Wert = nicht setzen; Add ist optional."); }
    if (t == ET_IF_VARIABLE) { SetWindowTextW(g_ev.lbl_name, L"Variable");
                  SetWindowTextW(g_ev.lbl_val1, L"Wert"); }
    if (t == ET_SOUND) { SetWindowTextW(g_ev.lbl_name, L"Sound-Name");
                  SetWindowTextW(g_ev.lbl_val1, L"Lautstärke"); }
    if (t == ET_EFFECT) { SetWindowTextW(g_ev.lbl_name, L"Effekt");
                  SetWindowTextW(g_ev.lbl_val1, L"Höhe");
                  SetWindowTextW(g_ev.lbl_val2, L"Farbe (hex)");
                  SetWindowTextW(g_ev.lbl_text, L"Effekt (sparkle/dust/burst)"); }
    if (t == ET_SCRIPT) SetWindowTextW(g_ev.lbl_name, L"Script-Name");
    if (t == ET_ITEM) { SetWindowTextW(g_ev.lbl_name, L"Item-ID");
                   SetWindowTextW(g_ev.lbl_val2, L"Menge (+/-)");
                   SetWindowTextW(g_ev.lbl_text, L"Negative Menge = nehmen, positive Menge = geben."); }
    if (t == ET_GOLD) SetWindowTextW(g_ev.lbl_val1, L"Gold (+/-)");
    if (t == ET_HEAL) { SetWindowTextW(g_ev.lbl_val1, L"HP");
                        SetWindowTextW(g_ev.lbl_text, L"Leeres HP-Feld heilt vollständig."); }
    if (t == ET_TELEPORT) { SetWindowTextW(g_ev.lbl_val1, L"X");
                  SetWindowTextW(g_ev.lbl_val2, L"Z"); }
    if (t == ET_MOVE_PLAYER) { SetWindowTextW(g_ev.lbl_val1, L"X");
                  SetWindowTextW(g_ev.lbl_val2, L"Z");
                  SetWindowTextW(g_ev.lbl_text, L"Neue Bewegungen sind relativ; bestehende behalten ihren Modus."); }
    if (t == ET_WEATHER) { SetWindowTextW(g_ev.lbl_name, L"Wetter");
                  SetWindowTextW(g_ev.lbl_val1, L"Intensität");
                  SetWindowTextW(g_ev.lbl_text, L"Wetter: kein, regen oder schnee."); }
    if (t == ET_SAVE_GAME || t == ET_LOAD_GAME)
        SetWindowTextW(g_ev.lbl_val1, L"Slot (1-3)");
    if (t == ET_WAIT) SetWindowTextW(g_ev.lbl_val1, L"Sekunden");
    if (t == ET_LOG) SetWindowTextW(g_ev.lbl_text, L"Log-Text");
    if (t == ET_LABEL || t == ET_JUMP) SetWindowTextW(g_ev.lbl_name, L"Marke");
    if (t == ET_COMMON_EVENT) {
        SetWindowTextW(g_ev.lbl_name, L"Gemeinsames Event (Name)");
        SetWindowTextW(g_ev.lbl_text, L"Name aus database.json \"common_events\"; der Interpreter führt die Befehle dort aus.");
    }
    if (t == ET_BUTTON_INPUT) {
        SetWindowTextW(g_ev.lbl_name, L"Variable");
        SetWindowTextW(g_ev.lbl_text, L"Tasten (eine pro Zeile, z. B. e, escape, up)");
    }
    if (t == ET_TEXT_OPTIONS) {
        SetWindowTextW(g_ev.lbl_name, L"Position (oben/mitte/unten)");
        SetWindowTextW(g_ev.lbl_val2, L"Transparent (1/0)");
        SetWindowTextW(g_ev.lbl_text, L"an/aus = Fensterrahmen; transparent 1 zeigt den Hintergrund.");
    }
    if (t == ET_IF_GOLD) { SetWindowTextW(g_ev.lbl_val1, L"Gold");
                           SetWindowTextW(g_ev.lbl_text, L"Vergleicht das Gold der Party (XP: Seite \"Gold\")."); }
    if (t == ET_IF_ITEM) { SetWindowTextW(g_ev.lbl_name, L"Item-ID");
                           SetWindowTextW(g_ev.lbl_val1, L"Anzahl");
                           SetWindowTextW(g_ev.lbl_text, L"Vergleicht die Menge dieses Items im Inventar."); }
    if (t == ET_IF_SCRIPT) SetWindowTextW(g_ev.lbl_text, L"Ruby-Ausdruck; wahr, wenn das Ergebnis nicht nil/false ist.");
    if (t == ET_VARIABLE) {
        SetWindowTextW(g_ev.lbl_name, L"Variable");
        SetWindowTextW(g_ev.lbl_val1, L"Wert/Grenze");
        SetWindowTextW(g_ev.lbl_text,
                       L"Quelle (Mitte) und Operation (links) - bei variable/item den Namen hier "
                       L"eintragen; Alte Befehle mit \"add\" werden beim Übernehmen umgestellt (XP 122).");
    }
    if (t == ET_ACTOR_HP || t == ET_ACTOR_SP || t == ET_ACTOR_EXP || t == ET_ACTOR_LEVEL) {
        SetWindowTextW(g_ev.lbl_name, L"Ziel (alle oder Actor-Name)");
        SetWindowTextW(g_ev.lbl_val1, L"Menge (+/-)");
        if (selected_source == 1)
            SetWindowTextW(g_ev.lbl_text, L"Spielvariable (Name); Operand wird als Ganzzahl gelesen.");
        else
            SetWindowTextW(g_ev.lbl_text,
                           L"Positiv heilt bzw. erhöht, negativ senkt. EXP kann eine Stufe auslösen "
                           L"(XP 311/312/315/316).");
    }
    if (t == ET_ACTOR_PARAM) {
        SetWindowTextW(g_ev.lbl_val2, L"Menge (+/-)");
        SetWindowTextW(g_ev.lbl_text, selected_source == 1
            ? L"Spielvariable (Name); Operand wird als Ganzzahl gelesen."
            : L"Konstante oder Spielvariable; positiv erhöht, negativ senkt (XP 317).");
    }
    if (t == ET_IF_ACTOR) {
        SetWindowTextW(g_ev.lbl_name, L"Actor (ID oder Name)");
        SetWindowTextW(g_ev.lbl_text,
                       L"Zweigt je nach Team-Mitgliedschaft; Rune3D führt alle Datenbank-Helden im Team (XP 111).");
    }
    if (t == ET_IF_BUTTON) {
        SetWindowTextW(g_ev.lbl_name, L"Taste (z. B. e, space, f1)");
        SetWindowTextW(g_ev.lbl_text,
                       L"Zweigt im Frame des Tastendrucks; Name wie bei der Tasteneingabe (XP 111).");
    }
    if (t == ET_IF_BATTLE_RESULT) {
        SetWindowTextW(g_ev.lbl_name, L"Ergebnis (sieg/flucht/niederlage)");
        SetWindowTextW(g_ev.lbl_text,
                       L"Zweigt nach dem Ergebnis des letzten Kampfs (XP 601–603). "
                       L"Ohne Kampf gilt sonst.");
    }
    if (t == ET_MENU) SetWindowTextW(g_ev.lbl_text,
        L"Öffnet das Spielmenü (XP 351) - wie $game_temp.menu_calling aus einem Script.");
    // Etappe 23: Musik sichern/merken (XP 243/244/247/248), ohne Felder.
    if (t == ET_SAVE_BGM) SetWindowTextW(g_ev.lbl_text,
        L"Merkt die laufende Musik ($game_system.bgm_memorize, XP 243); "
        L"„Musik zurückholen“ spielt sie später wieder.");
    if (t == ET_RESUME_BGM) SetWindowTextW(g_ev.lbl_text,
        L"Spielt die gemerkte Musik wieder (XP 244); ohne Merker stoppt sie.");
    if (t == ET_MEMORIZE_AUDIO) SetWindowTextW(g_ev.lbl_text,
        L"Merkt Musik und Hintergrundklang gleichzeitig (XP 247).");
    if (t == ET_RESTORE_AUDIO) SetWindowTextW(g_ev.lbl_text,
        L"Holt Musik und Hintergrundklang aus dem Merker zurück (XP 248).");
    if (t == ET_STATE) {
        SetWindowTextW(g_ev.lbl_name, L"Zustand (ID oder Name)");
        SetWindowTextW(g_ev.lbl_val1, L"Ziel (alle oder Held)");
        SetWindowTextW(g_ev.lbl_val2, L"Modus (add/remove)");
        SetWindowTextW(g_ev.lbl_text,
                       L"Setzt oder entfernt einen Zustand aus database.json 'states' (XP 313). "
                       L"Dauer in Kampfrunden optional per JSON-Feld 'turns'.");
    }
    if (t == ET_ACTOR_PARAM) {
        SetWindowTextW(g_ev.lbl_name, L"Parameter (max_hp/max_mp/atk/def/spi/agi)");
        SetWindowTextW(g_ev.lbl_val1, L"Ziel (alle oder Held)");
        SetWindowTextW(g_ev.lbl_val2, L"Menge (+/-)");
        SetWindowTextW(g_ev.lbl_text,
                       L"Ändert den Parameter um die Menge (XP 317). HP und MP werden "
                       L"gekappt, wenn das Maximum unter den aktuellen Wert sinkt.");
    }
    if (t == ET_ACTOR_NAME) {
        SetWindowTextW(g_ev.lbl_name, L"Held (ID oder Name)");
        SetWindowTextW(g_ev.lbl_val1, L"Neuer Name");
        SetWindowTextW(g_ev.lbl_text,
                       L"Benennt genau einen Helden um (XP 320); der Name steht danach in "
                       L"Menü, Kampf und Spielstand.");
    }
    if (t == ET_ACTOR_SKILL) {
        SetWindowTextW(g_ev.lbl_name, L"Fertigkeit (ID oder Name)");
        SetWindowTextW(g_ev.lbl_val1, L"Ziel (alle oder Held)");
        SetWindowTextW(g_ev.lbl_val2, L"Modus (add/remove)");
        SetWindowTextW(g_ev.lbl_text,
                       L"Lernt oder vergisst eine Fertigkeit aus database.json 'skills' (XP 318).");
    }
    if (t == ET_SHOW_PICTURE) {
        SetWindowTextW(g_ev.lbl_name, L"Bilddatei (PNG/BMP im Projekt)");
        SetWindowTextW(g_ev.lbl_val1, L"Bildnummer (1-50)");
        SetWindowTextW(g_ev.lbl_val2, L"x (Pixel)");
        SetWindowTextW(g_ev.lbl_val3, L"y (Pixel)");
        SetWindowTextW(g_ev.lbl_text,
                       L"Zoom, Deckkraft und Blend bleiben in der JSON-Datei "
                       L"(XP-Defaults 100 %, 255, normal).");
    }
    if (t == ET_MOVE_PICTURE) {
        SetWindowTextW(g_ev.lbl_name, L"Bildnummer (1-50)");
        SetWindowTextW(g_ev.lbl_val1, L"x (Pixel)");
        SetWindowTextW(g_ev.lbl_val2, L"y (Pixel)");
        SetWindowTextW(g_ev.lbl_val3, L"Dauer (Frames)");
        SetWindowTextW(g_ev.lbl_text, L"Weitere Ziele (Zoom, Deckkraft) nur per JSON.");
    }
    if (t == ET_ROTATE_PICTURE) {
        SetWindowTextW(g_ev.lbl_val1, L"Bildnummer (1-50)");
        SetWindowTextW(g_ev.lbl_val2, L"Grad pro Frame");
        SetWindowTextW(g_ev.lbl_text, L"Negativ dreht linksherum, 0 hält an (XP 233).");
    }
    if (t == ET_TINT_PICTURE) {
        SetWindowTextW(g_ev.lbl_name, L"Farbton r,g,b,grau (-255..255)");
        SetWindowTextW(g_ev.lbl_val1, L"Bildnummer (1-50)");
        SetWindowTextW(g_ev.lbl_val2, L"Dauer (Frames)");
        SetWindowTextW(g_ev.lbl_text,
                       L"Dämpft die Gegenkanäle des Bildes (Multiplikation, XP 234).");
    }
    if (t == ET_ERASE_PICTURE) {
        SetWindowTextW(g_ev.lbl_val1, L"Bildnummer (1-50)");
        SetWindowTextW(g_ev.lbl_text, L"Entfernt das Bild mit dieser Nummer (XP 235).");
    }
    if (t == ET_SHAKE) {
        SetWindowTextW(g_ev.lbl_val1, L"Stärke (1-9)");
        SetWindowTextW(g_ev.lbl_val2, L"Tempo (1-9)");
        SetWindowTextW(g_ev.lbl_val3, L"Dauer (Frames)");
        SetWindowTextW(g_ev.lbl_text,
                       L"Schüttelt die Kamera mit abnehmender Stärke (XP 225).");
    }
    if (t == ET_SCREEN_TONE) {
        SetWindowTextW(g_ev.lbl_name, L"Farbton r,g,b,grau (-255..255)");
        SetWindowTextW(g_ev.lbl_val1, L"Dauer (Frames)");
        SetWindowTextW(g_ev.lbl_text,
                       L"Überblendet den Ton über die Frames (40/s); 0 = sofort. "
                       L"Positive Kanäle legen Farbe auf, negative dunkeln (XP 223).");
    }
    if (t == ET_FLASH) {
        SetWindowTextW(g_ev.lbl_name, L"Farbe (weiss/rot/gruen/blau/gelb)");
        SetWindowTextW(g_ev.lbl_val1, L"Stärke (0-255)");
        SetWindowTextW(g_ev.lbl_val2, L"Frames (Abklingen)");
        SetWindowTextW(g_ev.lbl_text,
                       L"Kurzer Vollbildblitz, der über die Frames abklingt (XP 224).");
    }
    if (t == ET_NAME_INPUT) {
        SetWindowTextW(g_ev.lbl_name, L"Actor (ID oder Name)");
        SetWindowTextW(g_ev.lbl_val1, L"Max. Zeichen (1-16)");
        SetWindowTextW(g_ev.lbl_text,
                       L"Der Spieler tippt den Namen; E übernimmt, Esc bricht ab "
                       L"(an/aus = Abbruch erlaubt). XP 303.");
    }
    if (t == ET_SHOP) {
        SetWindowTextW(g_ev.lbl_text, L"Waren: eine pro Zeile als item oder item:preis "
                                      L"(ohne Preis gilt der Datenbankpreis).");
    }
    if (t == ET_PARTY_MEMBER) {
        SetWindowTextW(g_ev.lbl_name, L"Actor (ID oder Name)");
        SetWindowTextW(g_ev.lbl_val1, L"Modus (add/remove)");
        SetWindowTextW(g_ev.lbl_text,
                       L"add nimmt den Helden ins Team, remove entfernt ihn (das letzte Mitglied bleibt). "
                       L"Team-Mitglieder steuern Kampf, Menü und Wenn-Actor (XP 129).");
    }
    if (t == ET_TIMER) { SetWindowTextW(g_ev.lbl_name, L"Modus (start/stop)");
                         SetWindowTextW(g_ev.lbl_val1, L"Sekunden");
                         SetWindowTextW(g_ev.lbl_text, L"start zeigt die Restzeit oben rechts, stop blendet sie aus (XP 124)."); }
    if (t == ET_SAVE_ACCESS) SetWindowTextW(g_ev.lbl_text, L"an = Speichern erlauben, aus = sperren ($game_system.save_disabled).");
    if (t == ET_MENU_ACCESS) SetWindowTextW(g_ev.lbl_text, L"an = Menü erlauben, aus = sperren ($game_system.menu_disabled).");
    if (t == ET_ENCOUNTER_ACCESS) SetWindowTextW(g_ev.lbl_text, L"an = Zufallskämpfe erlauben, aus = sperren.");
    if (t == ET_LOOP) SetWindowTextW(g_ev.lbl_text, L"Schleife: Befehle im Zweig \"Schleife:\" werden wiederholt (break beendet sie).");
    if (t == ET_BREAK) SetWindowTextW(g_ev.lbl_text, L"Verlässt die innerste Schleife.");
    if (t == ET_EXIT_EVENT) SetWindowTextW(g_ev.lbl_text, L"Beendet dieses Event sofort (Rest der Liste läuft nicht).");
    if (t == ET_ERASE_EVENT) SetWindowTextW(g_ev.lbl_text, L"Löscht dieses Event bis zum nächsten Kartenwechsel.");
    if (t == ET_CHOICES) SetWindowTextW(g_ev.lbl_text, L"Optionen (eine pro Zeile)");
}

bool ev_same_path(const EventCommandPath& a, const EventCommandPath& b);   // B4 (Definition unten)

void ev_refresh_cmds() {
    if (!g_ev.list_cmds) return;
    EventSyncGuard sync;
    // B4: Mehrfachauswahl über den Neuaufbau hinweg erhalten — identifiziert
    // über Pfad+Index statt über die volatile Listenposition. Nach einer
    // Strukturänderung passen die alten Identitäten nicht mehr (Auswahl fällt
    // zurück), bei reiner Selektion bleibt sie bestehen.
    std::vector<std::pair<EventCommandPath, int>> selected_cmds;
    {
        const LRESULT n = SendMessageW(g_ev.list_cmds, LB_GETSELITEMS, 0, 0);
        if (n > 0) {
            std::vector<int> rows(static_cast<size_t>(n));
            const LRESULT got = SendMessageW(g_ev.list_cmds, LB_GETSELITEMS, static_cast<WPARAM>(n),
                                             reinterpret_cast<LPARAM>(rows.data()));
            for (LRESULT i = 0; i < got; ++i) {
                const LRESULT data = SendMessageW(g_ev.list_cmds, LB_GETITEMDATA, static_cast<WPARAM>(rows[static_cast<size_t>(i)]), 0);
                if (data == LB_ERR || data < 0 || static_cast<size_t>(data) >= g_ev.refs.size()) continue;
                const EventCmdRef& r = g_ev.refs[static_cast<size_t>(data)];
                if (!r.header && r.index >= 0) selected_cmds.emplace_back(r.path, r.index);
            }
        }
    }
    SendMessageW(g_ev.list_cmds, LB_RESETCONTENT, 0, 0);
    g_ev.refs.clear();
    const JsonValue* cmds = ev_selected_commands();
    if (cmds) ev_flatten(*cmds, 0, {});
    // B4: aktiver Filter blendet nicht passende Zeilen aus (Kopfzeilen nur ohne
    // Filter). Die refs bleiben vollständig; die ListBox-Zeile trägt den
    // ref-Index als ItemData, damit Auswahl und Filter entkoppelt sind.
    const bool filtering = !g_ev.cmd_search.empty();
    for (size_t i = 0; i < g_ev.refs.size(); ++i) {
        const EventCmdRef& r = g_ev.refs[i];
        if (filtering && (r.header || !event_command_label_matches(r.label, g_ev.cmd_search))) continue;
        std::string text(static_cast<size_t>(r.depth) * 2, ' ');
        if (r.header) text += "-> ";
        text += r.label;
        const std::wstring wide = utf8_to_wide(text);
        const int row = static_cast<int>(SendMessageW(g_ev.list_cmds, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wide.c_str())));
        if (row >= 0) SendMessageW(g_ev.list_cmds, LB_SETITEMDATA, static_cast<WPARAM>(row), static_cast<LPARAM>(i));
    }
    if (g_ev.sel_cmd < 0 || static_cast<size_t>(g_ev.sel_cmd) >= g_ev.refs.size()) g_ev.sel_cmd = -1;
    if (selected_cmds.size() > 1) {
        const LRESULT rows = SendMessageW(g_ev.list_cmds, LB_GETCOUNT, 0, 0);
        int caret = -1;
        for (LRESULT row = 0; row < rows; ++row) {
            const LRESULT data = SendMessageW(g_ev.list_cmds, LB_GETITEMDATA, static_cast<WPARAM>(row), 0);
            if (data == LB_ERR || data < 0 || static_cast<size_t>(data) >= g_ev.refs.size()) continue;
            const EventCmdRef& r = g_ev.refs[static_cast<size_t>(data)];
            if (r.header || r.index < 0) continue;
            for (const auto& sc : selected_cmds) {
                if (sc.second == r.index && ev_same_path(sc.first, r.path)) {
                    SendMessageW(g_ev.list_cmds, LB_SETSEL, 1, static_cast<LPARAM>(row));
                    if (static_cast<int>(data) == g_ev.sel_cmd) caret = static_cast<int>(row);
                    break;
                }
            }
        }
        if (caret >= 0) SendMessageW(g_ev.list_cmds, LB_SETCARETINDEX, static_cast<WPARAM>(caret), 0);
    } else {
        listbox_select_data(g_ev.list_cmds, static_cast<LPARAM>(g_ev.sel_cmd));
    }
    std::wstring target = L"Ziel: Wurzel";
    if (g_ev.sel_cmd >= 0) {
        const EventCmdRef& r = g_ev.refs[static_cast<size_t>(g_ev.sel_cmd)];
        if (r.header) target = r.insertable ? L"Ziel: Zweig (Doppelklick = einfuegen)" : L"Zweig nicht bearbeitbar";
        else if (!r.path.empty()) target = L"Ziel: Zweig-Ebene";
    }
    SetWindowTextW(g_ev.lbl_insert, target.c_str());
}

void ev_load_cmd_form() {
    EventSyncGuard sync;
    const JsonValue* command = nullptr;
    bool leaf = false;
    if (g_ev.page_active && g_ev.sel_cmd >= 0 && static_cast<size_t>(g_ev.sel_cmd) < g_ev.refs.size()) {
        const EventCmdRef& ref = g_ev.refs[static_cast<size_t>(g_ev.sel_cmd)];
        JsonValue* event = ev_selected_event();
        std::string error;
        JsonValue* list = ref.header || !event ? nullptr : event_command_list_mutable(
            *event, static_cast<size_t>(g_ev.sel_page), ref.path, false, error);
        if (list && ref.index >= 0 && static_cast<size_t>(ref.index) < list->arr.size()) {
            command = &list->arr[static_cast<size_t>(ref.index)];
            leaf = true;
        }
    }
    g_ev.command_active = g_ev.page_active;
    g_ev.command_before = command ? event_command_form_read(*command) : EventCommandForm{};
    SendMessageW(g_ev.cb_ce_type, CB_SETCURSEL, static_cast<WPARAM>(g_ev.command_before.type), 0);
    SendMessageW(g_ev.cb_ce_op, CB_SETCURSEL, static_cast<WPARAM>(g_ev.command_before.op), 0);
    SendMessageW(g_ev.cb_ce_bool, CB_SETCURSEL, static_cast<WPARAM>(g_ev.command_before.flag), 0);
    SendMessageW(g_ev.cb_ce_source, CB_SETCURSEL,
                 static_cast<WPARAM>(g_ev.command_before.source), 0);
    ev_install_field(g_ev.ed_ce_name, g_ev.command_before.name, g_ev.command_active, g_ev.command_editable[0]);
    ev_install_field(g_ev.ed_ce_val1, g_ev.command_before.val1, g_ev.command_active, g_ev.command_editable[1]);
    ev_install_field(g_ev.ed_ce_val2, g_ev.command_before.val2, g_ev.command_active, g_ev.command_editable[2]);
    ev_install_field(g_ev.ed_ce_val3, g_ev.command_before.val3, g_ev.command_active, g_ev.command_editable[3]);
    ev_install_field(g_ev.ed_ce_text, g_ev.command_before.text, g_ev.command_active, g_ev.command_editable[4]);
    for (int id : {IDEV_APPLYCMD, IDEV_DELCMD, IDEV_UP, IDEV_DOWN}) EnableWindow(GetDlgItem(g_ev.win, id), leaf ? TRUE : FALSE);
    const bool selected = g_ev.sel_cmd >= 0 && static_cast<size_t>(g_ev.sel_cmd) < g_ev.refs.size();
    const bool can_insert = g_ev.command_active && (!selected ||
        !g_ev.refs[static_cast<size_t>(g_ev.sel_cmd)].header || g_ev.refs[static_cast<size_t>(g_ev.sel_cmd)].insertable);
    EnableWindow(GetDlgItem(g_ev.win, IDEV_INSERT), can_insert ? TRUE : FALSE);
    ev_cmd_visibility();
    ev_update_status();
}

void ev_refresh() {
    EventSyncGuard sync;
    ev_refresh_events();
    ev_refresh_fields();
    ev_refresh_pages();
    ev_refresh_page_fields();
    ev_refresh_cmds();
    ev_load_cmd_form();
}

bool ev_current_event_form(EventForm& form) {
    form = g_ev.event_before;
    if (!g_ev.event_active) return true;
    return ev_read_field(g_ev.ed_name, g_ev.event_editable[0], form.name) &&
           ev_read_field(g_ev.ed_x, g_ev.event_editable[1], form.x) &&
           ev_read_field(g_ev.ed_z, g_ev.event_editable[2], form.z) &&
           ev_read_field(g_ev.ed_radius, g_ev.event_editable[3], form.radius);
}

bool ev_current_page_form(EventPageForm& form) {
    form = g_ev.page_before;
    if (!g_ev.page_active) return true;
    form.trigger = static_cast<int>(SendMessageW(g_ev.cb_trigger, CB_GETCURSEL, 0, 0));
    form.switch_value = static_cast<int>(SendMessageW(g_ev.cb_cswval, CB_GETCURSEL, 0, 0));
    form.variable_op = static_cast<int>(SendMessageW(g_ev.cb_cvop, CB_GETCURSEL, 0, 0));
    form.self_letter = static_cast<int>(SendMessageW(g_ev.cb_cself, CB_GETCURSEL, 0, 0));
    form.self_value = static_cast<int>(SendMessageW(g_ev.cb_cselfval, CB_GETCURSEL, 0, 0));
    return ev_read_field(g_ev.ed_cswitch, g_ev.page_editable[0], form.switch_name) &&
           ev_read_field(g_ev.ed_cvar, g_ev.page_editable[1], form.variable_name) &&
           ev_read_field(g_ev.ed_cvval, g_ev.page_editable[2], form.variable_value);
}

bool ev_current_command_form(EventCommandForm& form) {
    form = g_ev.command_before;
    if (!g_ev.command_active) return true;
    form.type = static_cast<int>(SendMessageW(g_ev.cb_ce_type, CB_GETCURSEL, 0, 0));
    form.op = static_cast<int>(SendMessageW(g_ev.cb_ce_op, CB_GETCURSEL, 0, 0));
    form.flag = static_cast<int>(SendMessageW(g_ev.cb_ce_bool, CB_GETCURSEL, 0, 0));
    form.source = static_cast<int>(SendMessageW(g_ev.cb_ce_source, CB_GETCURSEL, 0, 0));
    return ev_read_field(g_ev.ed_ce_name, g_ev.command_editable[0], form.name) &&
           ev_read_field(g_ev.ed_ce_val1, g_ev.command_editable[1], form.val1) &&
           ev_read_field(g_ev.ed_ce_val2, g_ev.command_editable[2], form.val2) &&
           ev_read_field(g_ev.ed_ce_val3, g_ev.command_editable[3], form.val3) &&
           ev_read_field(g_ev.ed_ce_text, g_ev.command_editable[4], form.text);
}

bool event_editor_pending() {
    if (!g_ev.win || !IsWindow(g_ev.win)) return false;
    EventForm ev; EventPageForm page; EventCommandForm command;
    return !ev_current_event_form(ev) || !ev_current_page_form(page) || !ev_current_command_form(command) ||
           (g_ev.event_active && !event_form_equal(ev, g_ev.event_before)) ||
           (g_ev.page_active && !event_page_form_equal(page, g_ev.page_before)) ||
           (g_ev.command_active && !event_command_form_equal(command, g_ev.command_before));
}

void ev_error(const EventEdit& edit) {
    const std::wstring message = utf8_to_wide(edit.error + "\nEs wurde nichts übernommen.");
    data_prompt(g_ev.win, message.c_str(), L"Event-Editor", MB_OK | MB_ICONWARNING);
    HWND focus = nullptr;
    if (edit.field == "name") focus = g_ev.ed_name;
    else if (edit.field == "x") focus = g_ev.ed_x;
    else if (edit.field == "z") focus = g_ev.ed_z;
    else if (edit.field == "radius") focus = g_ev.ed_radius;
    else if (edit.field == "trigger") focus = g_ev.cb_trigger;
    else if (edit.field == "switch_name") focus = g_ev.ed_cswitch;
    else if (edit.field == "switch_value") focus = g_ev.cb_cswval;
    else if (edit.field == "variable_name") focus = g_ev.ed_cvar;
    else if (edit.field == "variable_op") focus = g_ev.cb_cvop;
    else if (edit.field == "variable_value") focus = g_ev.ed_cvval;
    else if (edit.field == "self_letter") focus = g_ev.cb_cself;
    else if (edit.field == "self_value") focus = g_ev.cb_cselfval;
    else if (edit.field == "cmd_type") focus = g_ev.cb_ce_type;
    else if (edit.field == "cmd_name") focus = g_ev.ed_ce_name;
    else if (edit.field == "cmd_val1") focus = g_ev.ed_ce_val1;
    else if (edit.field == "cmd_val2") focus = g_ev.ed_ce_val2;
    else if (edit.field == "cmd_val3") focus = g_ev.ed_ce_val3;
    else if (edit.field == "cmd_text") focus = g_ev.ed_ce_text;
    else if (edit.field == "cmd_op") focus = g_ev.cb_ce_op;
    else if (edit.field == "cmd_flag") focus = g_ev.cb_ce_bool;
    else if (edit.field == "cmd_source") focus = g_ev.cb_ce_source;
    if (focus && IsWindowEnabled(focus) && IsWindowVisible(focus)) {
        SetFocus(focus);
        // Bei Fehlern kann das Feld auch nach einer MessageBox außerhalb des
        // gerade sichtbaren Ausschnitts liegen.
        event_view_reveal(g_ev.view, g_ev.win, focus);
        g_ev.view.last_focus = GetFocus();
    }
}

bool ev_confirm_edit(const EventEdit& edit) {
    std::wstring text;
    if (edit.converts_command)
        text += L"Der Befehlstyp wird ersetzt. Alte Felder, Zusatzdaten und Zweige dieses Befehls gehen verloren.\r\n";
    if (edit.removes_condition)
        text += L"Eine Bedingung wird einschließlich ihrer Zusatzfelder entfernt.\r\n";
    if (edit.replaces_invalid)
        text += L"Fehlerhafte/nicht darstellbare oder nicht mehr verwendete Altdaten werden ersetzt oder entfernt.\r\n";
    if (edit.renames_event)
        text += L"Der Eventname wird geändert. Bestehende Spielstände und Self-Switches verwenden den alten Namen und werden nicht umbenannt.\r\n";
    if (edit.reassigns_choices)
        text += L"Wahlzweige bleiben nach Index erhalten. Umordnen/Entfernen von Optionen ändert ihre Zuordnung; zusätzliche Zweige bleiben im JSON.\r\n";
    if (text.empty()) return true;
    text += L"\r\nTrotzdem übernehmen?";
    return data_prompt(g_ev.win, text.c_str(), L"Event-Daten ändern",
                       MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES;
}

enum class EvCommandApply { None, Auto, Update, Insert };

// Beliebige Kombination der drei Formulare zuerst gemeinsam auf einer Kopie
// validieren. Bei Fehler oder abgelehnter Warnung bleibt auch g.dirty gleich.
bool ev_apply(bool event_fields, bool page_fields, EvCommandApply command_mode) {
    JsonValue* current = ev_selected_event();
    if (!current) return !event_fields && !page_fields && command_mode == EvCommandApply::None;
    EventBatch batch;
    batch.page = g_ev.sel_page >= 0 ? static_cast<size_t>(g_ev.sel_page) : 0;
    batch.event_fields = event_fields && g_ev.event_active;
    batch.page_fields = page_fields && g_ev.page_active;
    batch.event_before = g_ev.event_before; batch.page_before = g_ev.page_before;
    batch.command_before = g_ev.command_before;
    if ((batch.event_fields && !ev_current_event_form(batch.event_after)) ||
        (batch.page_fields && !ev_current_page_form(batch.page_after)) ||
        (command_mode != EvCommandApply::None && g_ev.command_active && !ev_current_command_form(batch.command_after))) {
        ev_error(event_failure(*current, "", "Ein Formular enthält ungültiges Unicode oder konnte nicht vollständig gelesen werden."));
        return false;
    }
    if (command_mode != EvCommandApply::None && g_ev.command_active) {
        if (command_mode == EvCommandApply::Auto && event_command_form_equal(batch.command_after, g_ev.command_before))
            command_mode = EvCommandApply::None;
        if (command_mode != EvCommandApply::None) {
            const bool selected = g_ev.sel_cmd >= 0 && static_cast<size_t>(g_ev.sel_cmd) < g_ev.refs.size();
            const EventCmdRef ref = selected ? g_ev.refs[static_cast<size_t>(g_ev.sel_cmd)] : EventCmdRef{};
            const bool leaf = selected && !ref.header && ref.index >= 0;
            if (command_mode == EvCommandApply::Auto) command_mode = leaf ? EvCommandApply::Update : EvCommandApply::Insert;
            if (command_mode == EvCommandApply::Update && !leaf) {
                ev_error(event_failure(*current, "commands", "Bitte einen Befehl auswählen.")); return false;
            }
            if (command_mode == EvCommandApply::Insert && selected && ref.header && !ref.insertable) {
                ev_error(event_failure(*current, "commands", "Dieser Zweig ist beschädigt oder nicht eindeutig.")); return false;
            }
            const bool fresh = command_mode == EvCommandApply::Insert ||
                               batch.command_before.type != batch.command_after.type;
            if (fresh && !event_command_fields_available(batch.command_after.type, g_ev.command_editable)) {
                ev_error(event_failure(*current, "commands",
                    "Ein für diesen neuen Befehl benötigtes Feld ist wegen seiner alten Länge/Darstellung geschützt. "
                    "Bitte den Editor erneut öffnen und einen leeren Befehlsentwurf verwenden."));
                return false;
            }
            batch.command = command_mode == EvCommandApply::Update ? EventCommandAction::Update : EventCommandAction::Insert;
            if (selected) batch.path = ref.path;
            if (leaf) batch.command_index = static_cast<size_t>(ref.index);
        }
    }
    const std::string original = json_write(*current);
    EventEdit edit = event_batch_prepare(*current, batch);
    if (!edit.ok) { ev_error(edit); return false; }
    if (batch.event_fields && batch.event_before.name != batch.event_after.name &&
        event_name_used(g.map_root, batch.event_after.name, g_ev.sel_event)) {
        ev_error(event_failure(*current, "name",
            "Dieser Name wird bereits von einem Event oder NPC verwendet. "
            "Bitte einen eindeutigen Namen wählen (Spielstände und Self-Switches)."));
        return false;
    }
    if (edit.changed && !ev_confirm_edit(edit)) return false;
    // Eine modale Rückfrage pumpt Nachrichten. Das Ziel vor dem Commit neu
    // prüfen, statt einen möglicherweise veralteten Zeiger zu verwenden.
    current = ev_selected_event();
    if (!current || json_write(*current) != original) {
        ev_error(event_failure(JsonValue{}, "event", "Das Event wurde während der Rückfrage verändert.")); return false;
    }
    if (edit.changed) {
        // Z8: ganze Karte in den Undo-Schnappschuss (Event, Seiten, Befehle).
        push_undo("Event geändert");
        *current = std::move(edit.value);
        g.dirty = true;
    }
    if (batch.event_fields) g_ev.event_before = batch.event_after;
    if (batch.page_fields) g_ev.page_before = batch.page_after;
    EventSyncGuard sync;
    ev_refresh_events();
    ev_refresh_pages();
    if (batch.command == EventCommandAction::Insert) g_ev.sel_cmd = -1;
    ev_refresh_cmds();
    if (batch.command != EventCommandAction::None) ev_load_cmd_form();
    ev_update_status();
    if (edit.changed) update_title();
    return true;
}

bool resolve_event_edits() {
    if (!event_editor_pending()) return true;
    const int answer = data_prompt(g_ev.win,
        L"Nicht übernommene Event-, Seiten- oder Befehlseingaben übernehmen?\r\n"
        L"Ja ändert den ausgewählten Befehl; ohne Auswahl wird ein Entwurf eingefügt.\r\n\r\n"
        L"Ja: übernehmen   Nein: Eingaben verwerfen   Abbrechen: zurück",
        L"Event-Editor", MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON3);
    if (answer == IDYES) return ev_apply(true, true, EvCommandApply::Auto);
    if (answer != IDNO) return false;
    ev_refresh();
    return true;
}

bool ev_confirm_delete(const wchar_t* what) {
    std::wstring message = std::wstring(what) + L" wirklich löschen?\r\n"
        L"Auch enthaltene Befehle, Zweige und Zusatzdaten gehen verloren. F6-Löschen ist nicht rückgängig.";
    return data_prompt(g_ev.win, message.c_str(), L"Event-Daten löschen",
                       MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES;
}

bool ev_commit_structural(EventEdit edit) {
    if (!edit.ok) { ev_error(edit); return false; }
    JsonValue* event = ev_selected_event();
    if (!event) return false;
    if (edit.changed) {
        push_undo("Event-Seiten/Befehle geändert");   // Z8: Seiten/Befehle sind rückgängig zu machen
        *event = std::move(edit.value);
        g.dirty = true;
        update_title();
    }
    return true;
}

void ev_new_page() {
    if (!resolve_event_edits()) return;
    const JsonValue* event = ev_selected_event();
    if (!event) return;
    EventEdit edit = event_add_page_prepare(*event);
    if (!ev_commit_structural(std::move(edit))) return;
    event = ev_selected_event();
    g_ev.sel_page = static_cast<int>(event_page_count(*event)) - 1;
    g_ev.sel_cmd = -1;
    ev_refresh();
}

void ev_delete_page() {
    if (!resolve_event_edits()) return;
    const JsonValue* event = ev_selected_event();
    if (!event || g_ev.sel_page < 0 || event_page_count(*event) <= 1) return;
    if (!ev_confirm_delete(L"Diese Seite")) return;
    event = ev_selected_event();
    if (!event) return;
    EventEdit edit = event_delete_page_prepare(*event, static_cast<size_t>(g_ev.sel_page));
    if (!ev_commit_structural(std::move(edit))) return;
    event = ev_selected_event();
    if (static_cast<size_t>(g_ev.sel_page) >= event_page_count(*event))
        g_ev.sel_page = static_cast<int>(event_page_count(*event)) - 1;
    g_ev.sel_cmd = -1;
    ev_refresh();
}

bool ev_new_event_from_template(EventTemplateKind kind) {
    if (!resolve_event_edits()) return false;
    const float snap = active_grid();
    const double x = g.hover_valid && std::isfinite(g.hover_pos.x) ? g.hover_pos.x : 0.0;
    const double z = g.hover_valid && std::isfinite(g.hover_pos.z) ? g.hover_pos.z : 0.0;
    const double snapped_x = snap > 0.0f ? std::round(x / snap) * snap : x;
    const double snapped_z = snap > 0.0f ? std::round(z / snap) * snap : z;
    EventEdit edit = event_template_prepare(g.map_root, kind, snapped_x, snapped_z);
    if (!edit.ok || !edit.changed) { ev_error(edit); return false; }

    // Erst nach vollständiger Vorbereitung Karte und Verlauf verändern.
    push_undo(kind == EventTemplateKind::Blank ? "Event angelegt"
        : std::string("Event-Vorlage angelegt: ") + event_template_label(kind));
    JsonValue* events = g.map_root.find("events");
    if (!events) {
        g_ev.refs.clear();
        events = &g.map_root.set("events", JsonValue::make_arr());
        g.objects = g.map_root.find("objects");
    }
    events->arr.push_back(std::move(edit.value));
    g_ev.sel_event = static_cast<int>(events->arr.size()) - 1;
    g_ev.sel_page = 0; g_ev.sel_cmd = -1;
    g.dirty = true;
    ev_refresh(); update_title();
    return true;
}

void ev_new_event() {
    (void)ev_new_event_from_template(EventTemplateKind::Blank);
}

void ev_delete_event() {
    if (!resolve_event_edits() || !ev_selected_event()) return;
    if (!ev_confirm_delete(L"Dieses Event")) return;
    JsonValue* events = ev_events();
    if (!events || g_ev.sel_event < 0 || static_cast<size_t>(g_ev.sel_event) >= events->arr.size()) return;
    push_undo("Event gelöscht");   // Z8: gelöschtes Event samt Seiten/Befehlen zurückholen
    events->arr.erase(events->arr.begin() + g_ev.sel_event);
    if (g_ev.sel_event >= static_cast<int>(events->arr.size())) g_ev.sel_event = static_cast<int>(events->arr.size()) - 1;
    g_ev.sel_page = 0; g_ev.sel_cmd = -1;
    g.dirty = true; ev_refresh(); update_title();
}

void ev_duplicate_event() {
    if (!resolve_event_edits()) return;
    const JsonValue* event = ev_selected_event();
    if (!event) return;
    const int id = event_next_id(g.map_root);
    if (id <= 0) { ev_error(event_failure(*event, "events", "Keine freie Event-ID gefunden.")); return; }
    EventEdit edit = event_duplicate_prepare(*event, id, &g.map_root);
    if (!edit.ok) { ev_error(edit); return; }
    if (edit.unshifted_coordinate && data_prompt(g_ev.win,
            L"Mindestens eine Koordinate fehlt, ist ungültig oder kann nicht um eins verschoben werden. "
            L"Sie bleibt in der Kopie unverändert; die Kopie kann daher am selben Ort liegen. Fortfahren?",
            L"Event duplizieren", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    JsonValue* events = ev_events();
    if (!events || g_ev.sel_event < 0 || static_cast<size_t>(g_ev.sel_event) >= events->arr.size()) return;
    push_undo("Event dupliziert");   // Z8: Duplikat rückgängig
    events->arr.push_back(std::move(edit.value));
    g_ev.sel_event = static_cast<int>(events->arr.size()) - 1;
    g_ev.sel_page = 0; g_ev.sel_cmd = -1;
    g.dirty = true; ev_refresh(); update_title();
}

void ev_insert_command() { ev_apply(false, false, EvCommandApply::Insert); }
void ev_update_command() { ev_apply(false, false, EvCommandApply::Update); }

// B4: Mehrfachauswahl — Indizes der ausgewählten Befehle (Blätter) innerhalb
// derselben Liste wie der Fokus-Befehl. Kopfzeilen und andere Zweig-Ebenen
// bleiben außen vor, damit Löschen/Umsortieren ein Undo-Schritt auf genau
// einer Liste bleibt. ev_same_path steht weiter unten (Vorwärtsdeklaration).
bool ev_same_path(const EventCommandPath& a, const EventCommandPath& b);
std::vector<size_t> ev_selected_cmd_indices(const EventCommandPath& path) {
    std::vector<size_t> indices;
    if (!g_ev.list_cmds) return indices;
    const LRESULT n = SendMessageW(g_ev.list_cmds, LB_GETSELITEMS, 0, 0);
    if (n <= 0) return indices;
    std::vector<int> rows(static_cast<size_t>(n));
    const LRESULT got = SendMessageW(g_ev.list_cmds, LB_GETSELITEMS, static_cast<WPARAM>(n),
                                     reinterpret_cast<LPARAM>(rows.data()));
    if (got == LB_ERR) return indices;
    for (LRESULT i = 0; i < got; ++i) {
        const LRESULT data = SendMessageW(g_ev.list_cmds, LB_GETITEMDATA, static_cast<WPARAM>(rows[static_cast<size_t>(i)]), 0);
        if (data == LB_ERR || data < 0 || static_cast<size_t>(data) >= g_ev.refs.size()) continue;
        const EventCmdRef& r = g_ev.refs[static_cast<size_t>(data)];
        if (!r.header && r.index >= 0 && ev_same_path(r.path, path))
            indices.push_back(static_cast<size_t>(r.index));
    }
    return indices;
}

void ev_delete_command() {
    if (!resolve_event_edits()) return;
    if (g_ev.sel_cmd < 0 || static_cast<size_t>(g_ev.sel_cmd) >= g_ev.refs.size()) return;
    const EventCmdRef ref = g_ev.refs[static_cast<size_t>(g_ev.sel_cmd)];
    if (ref.header || ref.index < 0) return;
    const std::vector<size_t> multi = ev_selected_cmd_indices(ref.path);
    const bool many = multi.size() > 1;
    if (!ev_confirm_delete(many ? L"Diese Befehle" : L"Diesen Befehl")) return;
    const JsonValue* event = ev_selected_event();
    if (!event || g_ev.sel_page < 0) return;
    EventEdit edit;
    if (many) {
        edit.value = *event;
        std::string error;
        JsonValue* list = event_command_list_mutable(edit.value, static_cast<size_t>(g_ev.sel_page), ref.path, false, error);
        if (list && event_command_remove_selected(*list, multi)) edit.changed = true;
        else edit = event_failure(*event, "commands", error.empty() ? "Befehle nicht gefunden." : error);
    } else {
        edit = event_command_remove_or_move(*event, static_cast<size_t>(g_ev.sel_page), ref.path,
                                            static_cast<size_t>(ref.index), 0);
    }
    if (!ev_commit_structural(std::move(edit))) return;
    g_ev.sel_cmd = -1;
    ev_refresh_cmds(); ev_load_cmd_form();
}

// B4: Befehl in die Zwischenablage kopieren (tiefe Kopie, inkl. Zweigen).
void ev_copy_command() {
    if (!resolve_event_edits()) return;
    if (g_ev.sel_cmd < 0 || static_cast<size_t>(g_ev.sel_cmd) >= g_ev.refs.size()) return;
    const EventCmdRef ref = g_ev.refs[static_cast<size_t>(g_ev.sel_cmd)];
    if (ref.header || ref.index < 0) return;
    JsonValue* event = ev_selected_event();
    if (!event || g_ev.sel_page < 0) return;
    std::string error;
    JsonValue* list = event_command_list_mutable(*event, static_cast<size_t>(g_ev.sel_page), ref.path, false, error);
    if (!list || static_cast<size_t>(ref.index) >= list->arr.size()) return;
    g.command_clipboard = list->arr[static_cast<size_t>(ref.index)];   // tiefe Kopie
    status_mode(L"Befehl kopiert — Rechtsklick zum Einfügen");
}

// B4: Kopierten Befehl einfügen - nach dem ausgewählten Befehl, an den Anfang
// eines Zweig-Kopfes, ohne Auswahl ans Ende der Seitenliste. Ein Undo-Schritt.
void ev_paste_command() {
    if (!g.command_clipboard.is_obj()) return;
    if (!resolve_event_edits()) return;
    JsonValue* event = ev_selected_event();
    if (!event || g_ev.sel_page < 0) return;
    EventCommandPath pfad;
    size_t index = 0;
    if (g_ev.sel_cmd >= 0 && static_cast<size_t>(g_ev.sel_cmd) < g_ev.refs.size()) {
        const EventCmdRef& ref = g_ev.refs[static_cast<size_t>(g_ev.sel_cmd)];
        if (ref.header) {
            if (!ref.insertable) return;
            pfad = ref.path;   // zeigt bereits in den Zweig
            index = 0;
        } else {
            if (ref.index < 0) return;
            pfad = ref.path;
            index = static_cast<size_t>(ref.index) + 1;
        }
    } else {
        std::string error;
        JsonValue* list = event_command_list_mutable(*event, static_cast<size_t>(g_ev.sel_page), {}, false, error);
        index = list ? list->arr.size() : 0;
    }
    EventEdit edit = event_command_insert_copy(*event, static_cast<size_t>(g_ev.sel_page), pfad, index, g.command_clipboard);
    if (!ev_commit_structural(std::move(edit))) return;
    ev_refresh_cmds(); ev_load_cmd_form();
    status_mode(L"Befehl aus der Zwischenablage eingefügt (Strg+Z nimmt es zurück)");
}

bool ev_same_path(const EventCommandPath& a, const EventCommandPath& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].command != b[i].command || a[i].key != b[i].key || a[i].choice != b[i].choice) return false;
    return true;
}

// B4: Mehrfachauswahl als Block wieder auswählen (nach Umsortieren). Die
// ListBox-Zeilen tragen den ref-Index als ItemData; wir markieren alle Blätter,
// deren Index im neuen Blockbereich liegt und deren Pfad übereinstimmt.
void ev_select_cmd_block(const EventCommandPath& path, size_t begin, size_t count) {
    if (!g_ev.list_cmds) return;
    SendMessageW(g_ev.list_cmds, LB_SETSEL, 0, static_cast<LPARAM>(-1));   // alles abwählen
    const LRESULT rows = SendMessageW(g_ev.list_cmds, LB_GETCOUNT, 0, 0);
    int focus = -1;
    for (LRESULT row = 0; row < rows; ++row) {
        const LRESULT data = SendMessageW(g_ev.list_cmds, LB_GETITEMDATA, static_cast<WPARAM>(row), 0);
        if (data == LB_ERR || data < 0 || static_cast<size_t>(data) >= g_ev.refs.size()) continue;
        const EventCmdRef& r = g_ev.refs[static_cast<size_t>(data)];
        if (r.header || r.index < 0 || !ev_same_path(r.path, path)) continue;
        const size_t idx = static_cast<size_t>(r.index);
        if (idx >= begin && idx < begin + count) {
            SendMessageW(g_ev.list_cmds, LB_SETSEL, 1, static_cast<LPARAM>(row));
            if (focus < 0) { focus = static_cast<int>(row); g_ev.sel_cmd = static_cast<int>(data); }
        }
    }
    if (focus >= 0) {
        SendMessageW(g_ev.list_cmds, LB_SETCARETINDEX, static_cast<WPARAM>(focus), 0);
        SendMessageW(g_ev.list_cmds, LB_SETTOPINDEX, static_cast<WPARAM>(focus), 0);
    }
}

// B4: Alle Befehle der aktuellen Zweig-Ebene auswählen (Kontextmenü + Strg+A).
void ev_select_all_cmds() {
    if (!g_ev.list_cmds) return;
    EventCommandPath path;
    if (g_ev.sel_cmd >= 0 && static_cast<size_t>(g_ev.sel_cmd) < g_ev.refs.size())
        path = g_ev.refs[static_cast<size_t>(g_ev.sel_cmd)].path;
    const LRESULT rows = SendMessageW(g_ev.list_cmds, LB_GETCOUNT, 0, 0);
    for (LRESULT row = 0; row < rows; ++row) {
        const LRESULT data = SendMessageW(g_ev.list_cmds, LB_GETITEMDATA, static_cast<WPARAM>(row), 0);
        if (data == LB_ERR || data < 0 || static_cast<size_t>(data) >= g_ev.refs.size()) continue;
        const EventCmdRef& r = g_ev.refs[static_cast<size_t>(data)];
        if (!r.header && r.index >= 0 && ev_same_path(r.path, path))
            SendMessageW(g_ev.list_cmds, LB_SETSEL, 1, static_cast<LPARAM>(row));
    }
}

// B4: Beim Wechsel von Ereignis oder Seite den Befehlsfilter zurücksetzen, damit
// die neue Liste nicht versehentlich leer wirkt. Das Suchfeld wird im Sync-Modus
// geleert, damit sein EN_CHANGE nicht mitten im Wechsel neu aufbaut.
void ev_reset_cmd_search() {
    g_ev.cmd_search.clear();
    if (!g_ev.ed_cmd_search) return;
    const bool was = g_ev.syncing;
    g_ev.syncing = true;
    SetWindowTextW(g_ev.ed_cmd_search, L"");
    g_ev.syncing = was;
}

void ev_move_command(int delta) {
    if (!resolve_event_edits()) return;
    if (g_ev.sel_cmd < 0 || static_cast<size_t>(g_ev.sel_cmd) >= g_ev.refs.size()) return;
    const EventCmdRef ref = g_ev.refs[static_cast<size_t>(g_ev.sel_cmd)];
    const JsonValue* event = ev_selected_event();
    if (ref.header || ref.index < 0 || !event || g_ev.sel_page < 0) return;

    // B4: Mehrfachauswahl -> ganzen Block um eine Position verschieben.
    const std::vector<size_t> multi = ev_selected_cmd_indices(ref.path);
    if (multi.size() > 1) {
        EventEdit edit; edit.value = *event;
        std::string error;
        JsonValue* list = event_command_list_mutable(edit.value, static_cast<size_t>(g_ev.sel_page), ref.path, false, error);
        if (!list) return;
        const size_t size = list->arr.size();
        const std::vector<size_t> sel = event_command_selection_normalize(multi, size);
        if (sel.empty()) return;
        size_t target;
        if (delta < 0) { if (sel[0] == 0) return; target = sel[0] - 1; }
        else { if (sel.back() + 1 >= size) return; target = sel.back() + 2; }
        size_t before = 0; for (size_t idx : sel) if (idx < target) ++before;
        const size_t insert_pos = target - before;
        if (!event_command_move_selected(*list, sel, target)) return;   // No-Op
        edit.changed = true;
        if (!ev_commit_structural(std::move(edit))) return;
        g_ev.sel_cmd = -1;
        ev_refresh_cmds();
        ev_select_cmd_block(ref.path, insert_pos, sel.size());
        ev_load_cmd_form();
        return;
    }

    EventEdit edit = event_command_remove_or_move(*event, static_cast<size_t>(g_ev.sel_page), ref.path,
                                                 static_cast<size_t>(ref.index), delta);
    if (!edit.ok) { ev_error(edit); return; }
    if (!edit.changed || !ev_commit_structural(std::move(edit))) return;
    const int to = ref.index + (delta < 0 ? -1 : 1);
    g_ev.sel_cmd = -1;
    ev_refresh_cmds();
    for (size_t i = 0; i < g_ev.refs.size(); ++i) {
        const EventCmdRef& candidate = g_ev.refs[i];
        if (!candidate.header && candidate.index == to && ev_same_path(candidate.path, ref.path)) {
            g_ev.sel_cmd = static_cast<int>(i); break;
        }
    }
    listbox_select_data(g_ev.list_cmds, static_cast<LPARAM>(g_ev.sel_cmd));
    ev_load_cmd_form();
}

// B4: Drag-Umsortieren — die ausgewählten Befehle vor den Befehl unter dem
// Mauszeiger verschieben (nur innerhalb derselben Zweig-Ebene). Ein Undo-Schritt.
void ev_cmds_drop(HWND h, int x, int y) {
    if (!resolve_event_edits()) return;
    if (g_ev.sel_cmd < 0 || static_cast<size_t>(g_ev.sel_cmd) >= g_ev.refs.size()) return;
    const EventCmdRef focus = g_ev.refs[static_cast<size_t>(g_ev.sel_cmd)];
    if (focus.header || focus.index < 0) return;
    const LRESULT hit = SendMessageW(h, LB_ITEMFROMPOINT, 0, MAKELPARAM(x, y));
    if (HIWORD(hit) != 0 || LOWORD(hit) == LB_ERR) return;
    const LRESULT data = SendMessageW(h, LB_GETITEMDATA, static_cast<WPARAM>(LOWORD(hit)), 0);
    if (data == LB_ERR || data < 0 || static_cast<size_t>(data) >= g_ev.refs.size()) return;
    const EventCmdRef drop = g_ev.refs[static_cast<size_t>(data)];
    if (drop.header || drop.index < 0 || !ev_same_path(drop.path, focus.path)) return;
    const JsonValue* event = ev_selected_event();
    if (!event || g_ev.sel_page < 0) return;
    std::vector<size_t> sel = ev_selected_cmd_indices(focus.path);
    if (sel.empty()) sel.push_back(static_cast<size_t>(focus.index));
    EventEdit edit; edit.value = *event;
    std::string error;
    JsonValue* list = event_command_list_mutable(edit.value, static_cast<size_t>(g_ev.sel_page), focus.path, false, error);
    if (!list) return;
    sel = event_command_selection_normalize(sel, list->arr.size());
    const size_t target = static_cast<size_t>(drop.index);
    size_t before = 0; for (size_t idx : sel) if (idx < target) ++before;
    const size_t insert_pos = target - before;
    if (!event_command_move_selected(*list, sel, target)) return;   // No-Op
    edit.changed = true;
    if (!ev_commit_structural(std::move(edit))) return;
    g_ev.sel_cmd = -1;
    ev_refresh_cmds();
    ev_select_cmd_block(focus.path, insert_pos, sel.size());
    ev_load_cmd_form();
    status_mode(L"Befehle per Drag umsortiert (Strg+Z nimmt es zurück)");
}

// B4: Listbox-Subclass für Drag-Umsortieren. Ein Linksklick auf einen bereits
// ausgewählten Befehl erhält die Mehrfachauswahl (Standard-Selektion wird
// unterdrückt); zieht die Maus über die Schwelle, wird beim Loslassen umsortiert.
LRESULT CALLBACK ev_cmds_subclass(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    switch (msg) {
        case WM_KEYDOWN:
            // B4: Strg+A wählt alle Befehle der Ebene (wie das Kontextmenü).
            if (wp == 'A' && (GetKeyState(VK_CONTROL) & 0x8000)) { ev_select_all_cmds(); return 0; }
            break;
        case WM_CHAR:
            if (wp == 1) return 0;   // Strg+A erzeugt 0x01 — nicht als Suchbuchstaben schlucken
            break;
        case WM_LBUTTONDOWN: {
            g_ev.cmd_drag_potential = false;
            g_ev.cmd_dragging = false;
            g_ev.cmd_drag_start = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            const LRESULT hit = SendMessageW(h, LB_ITEMFROMPOINT, 0, MAKELPARAM(GET_X_LPARAM(lp), GET_Y_LPARAM(lp)));
            if (HIWORD(hit) == 0 && LOWORD(hit) != LB_ERR) {
                const int row = LOWORD(hit);
                if (SendMessageW(h, LB_GETSEL, static_cast<WPARAM>(row), 0) > 0) {
                    g_ev.cmd_drag_potential = true;
                    SendMessageW(h, LB_SETCARETINDEX, static_cast<WPARAM>(row), 0);
                    SetFocus(h);
                    SetCapture(h);
                    return 0;   // Auswahl fürs Ziehen nicht zusammenbrechen lassen
                }
            }
            break;
        }
        case WM_MOUSEMOVE: {
            if (g_ev.cmd_drag_potential && (wp & MK_LBUTTON)) {
                const int dx = GET_X_LPARAM(lp) - g_ev.cmd_drag_start.x;
                const int dy = GET_Y_LPARAM(lp) - g_ev.cmd_drag_start.y;
                const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
                if (ax > GetSystemMetrics(SM_CXDRAG) || ay > GetSystemMetrics(SM_CYDRAG))
                    g_ev.cmd_dragging = true;
            }
            break;
        }
        case WM_LBUTTONUP: {
            const bool was_dragging = g_ev.cmd_dragging;
            g_ev.cmd_drag_potential = false;
            g_ev.cmd_dragging = false;
            if (GetCapture() == h) ReleaseCapture();
            if (was_dragging) { ev_cmds_drop(h, GET_X_LPARAM(lp), GET_Y_LPARAM(lp)); return 0; }
            break;
        }
        case WM_CAPTURECHANGED:
            g_ev.cmd_drag_potential = false;
            g_ev.cmd_dragging = false;
            break;
        case WM_NCDESTROY:
            RemoveWindowSubclass(h, ev_cmds_subclass, 1);
            break;
    }
    return DefSubclassProc(h, msg, wp, lp);
}

HWND ev_control(const wchar_t* cls, const wchar_t* text, DWORD style,
                int x, int y, int w, int h, int id) {
    if (id != 0 && std::wcscmp(cls, L"Static") != 0) style |= WS_TABSTOP;
    return event_view_add(g_ev.view, g_ev.win, cls, text, style, x, y, w, h, id);
}

void ev_label(const wchar_t* text, int x, int y, int w) {
    ev_control(L"Static", text, 0, x, y, w, 20, 0);
}

void ev_queue_selection(int which) {
    if (!g_ev.win || which < 0 || which > 2 || g_ev.select_queued[which]) return;
    const UINT msg = which == 0 ? WM_EVENT_SELECT_EVENT : which == 1 ? WM_EVENT_SELECT_PAGE : WM_EVENT_SELECT_COMMAND;
    g_ev.select_queued[which] = PostMessageW(g_ev.win, msg, 0, 0) != 0;
    if (!g_ev.select_queued[which]) {
        HWND list = which == 0 ? g_ev.list_events : which == 1 ? g_ev.list_pages : g_ev.list_cmds;
        const int previous = which == 0 ? g_ev.sel_event : which == 1 ? g_ev.sel_page : g_ev.sel_cmd;
        listbox_select_data(list, static_cast<LPARAM>(previous));
    }
}

void event_requeue_selections() {
    if (!g_ev.win || !IsWindow(g_ev.win)) return;
    for (int i = 0; i < 3; ++i) if (g_ev.select_delayed[i]) {
        g_ev.select_delayed[i] = false;
        ev_queue_selection(i);
    }
}

int ev_list_selection(HWND list) {
    const LRESULT row = SendMessageW(list, LB_GETCURSEL, 0, 0);
    if (row == LB_ERR) return -1;
    const LRESULT item = SendMessageW(list, LB_GETITEMDATA, static_cast<WPARAM>(row), 0);
    return item == LB_ERR ? -1 : static_cast<int>(item);
}

bool ev_reconcile_selection(int which) {
    g_ev.select_queued[which] = false;
    HWND list = which == 0 ? g_ev.list_events : which == 1 ? g_ev.list_pages : g_ev.list_cmds;
    const int previous = which == 0 ? g_ev.sel_event : which == 1 ? g_ev.sel_page : g_ev.sel_cmd;
    const int next = ev_list_selection(list);
    if (next == previous) return true;
    EventCmdRef target;
    const bool has_target = which == 2 && next >= 0 && static_cast<size_t>(next) < g_ev.refs.size();
    if (has_target) target = g_ev.refs[static_cast<size_t>(next)];
    if (!resolve_event_edits()) {
        listbox_select_data(list, static_cast<LPARAM>(previous));
        return false;
    }
    if (which == 0) {
        g_ev.sel_event = next; g_ev.sel_page = 0; g_ev.sel_cmd = -1;
        ev_reset_cmd_search();   // B4: Filter nicht in das neue Ereignis mitnehmen
        ev_refresh();
    } else if (which == 1) {
        g_ev.sel_page = next; g_ev.sel_cmd = -1;
        ev_reset_cmd_search();   // B4: Filter nicht in die neue Seite mitnehmen
        ev_refresh();
    } else {
        // Eine bestätigte Änderung kann Kopfzeilen einfügen/entfernen; die
        // angeklickte Zeile deshalb anhand ihres Pfades wiederfinden.
        g_ev.sel_cmd = -1;
        if (has_target) for (size_t i = 0; i < g_ev.refs.size(); ++i) {
            const EventCmdRef& r = g_ev.refs[i];
            if (r.header == target.header && r.index == target.index && ev_same_path(r.path, target.path)) {
                g_ev.sel_cmd = static_cast<int>(i); break;
            }
        }
        ev_refresh_cmds();
        ev_load_cmd_form();
    }
    return true;
}

// Ein schneller Button- oder Schließen-Aufruf darf keine noch gepostete
// Listenauswahl übergehen und dadurch die vorherige Zeile bearbeiten.
// Dies läuft nur außerhalb von LBN_SELCHANGE, nie im Listen-Callback selbst.
bool ev_flush_queued_selections() {
    for (int i = 0; i < 3; ++i)
        if (g_ev.select_queued[i] && !ev_reconcile_selection(i)) return false;
    return true;
}

// Auch Aktionen des Haupt-/Projektfensters dürfen keine noch gepostete
// Auswahl ignorieren. Der Auswahlabgleich selbst ruft nur den Kern auf, damit
// diese Funktion nicht rekursiv denselben Listenwechsel bearbeitet.
bool resolve_event_editor() {
    // Andere moduslose Fenster können bereits gepostete Befehle während einer
    // MessageBox zustellen, selbst wenn sie inzwischen deaktiviert wurden.
    if (g.data_prompt_active) return false;
    return ev_flush_queued_selections() && resolve_event_edits();
}

// B4: Zeilenhöhe der Seitenliste aus der aktuellen Schrift (DPI-fest); das
// Icon braucht mindestens 16 px, daher nie unter 20 px.
int ev_page_row_height() {
    HWND list = g_ev.list_pages;
    if (!list) return 20;
    HFONT font = reinterpret_cast<HFONT>(SendMessageW(list, WM_GETFONT, 0, 0));
    HDC dc = GetDC(list);
    int height = 20;
    if (dc) {
        HGDIOBJ of = font ? SelectObject(dc, font) : nullptr;
        TEXTMETRICW tm{};
        if (GetTextMetricsW(dc, &tm)) height = tm.tmHeight + 6;
        if (of) SelectObject(dc, of);
        ReleaseDC(list, dc);
    }
    return height < 20 ? 20 : height;
}

// B4: Trigger-Icon je Seite (statt reinem Text). Kleine, markante GDI-Form in
// 16×16: Aktion = grüner Kreis, Berührung = blauer Pfeil, Automatisch = oranges
// Quadrat, Parallel = zwei violette Balken. Der Index kommt portabel aus
// event_trigger_icon (kopflos geprüft).
void ev_draw_trigger_icon(HDC dc, int x, int y, int icon) {
    const RECT box{x, y, x + 16, y + 16};
    HBRUSH brush = nullptr;
    switch (icon) {
        case 1: {   // Berührung: blauer Pfeil nach rechts
            brush = CreateSolidBrush(RGB(40, 110, 220));
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(40, 110, 220));
            HGDIOBJ ob = SelectObject(dc, brush), op = SelectObject(dc, pen);
            POINT pts[3] = {{x + 3, y + 3}, {x + 3, y + 13}, {x + 13, y + 8}};
            Polygon(dc, pts, 3);
            SelectObject(dc, ob); SelectObject(dc, op);
            DeleteObject(brush); DeleteObject(pen);
            return;
        }
        case 2:     // Automatisch: oranges Quadrat
            brush = CreateSolidBrush(RGB(230, 140, 20));
            break;
        case 3: {   // Parallel: zwei violette Balken
            brush = CreateSolidBrush(RGB(150, 70, 200));
            HGDIOBJ ob = SelectObject(dc, brush);
            RECT a{x + 3, y + 3, x + 7, y + 13}, b{x + 9, y + 3, x + 13, y + 13};
            FillRect(dc, &a, brush); FillRect(dc, &b, brush);
            SelectObject(dc, ob); DeleteObject(brush);
            return;
        }
        default:    // Aktion: grüner Kreis
            brush = CreateSolidBrush(RGB(40, 170, 70));
            HGDIOBJ ob = SelectObject(dc, brush);
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(40, 170, 70));
            HGDIOBJ op = SelectObject(dc, pen);
            Ellipse(dc, box.left + 2, box.top + 2, box.right - 2, box.bottom - 2);
            SelectObject(dc, ob); SelectObject(dc, op);
            DeleteObject(brush); DeleteObject(pen);
            return;
    }
    if (brush) {
        HGDIOBJ ob = SelectObject(dc, brush);
        Rectangle(dc, box.left + 2, box.top + 2, box.right - 2, box.bottom - 2);
        SelectObject(dc, ob); DeleteObject(brush);
    }
}

// B4: Owner-Draw der Seitenliste — Trigger-Icon links, Vorschautext rechts.
void ev_draw_page_item(LPDRAWITEMSTRUCT dis) {
    if (!dis || dis->CtlType != ODT_LISTBOX || dis->CtlID != IDEV_PAGES) return;
    HDC dc = dis->hDC;
    RECT rc = dis->rcItem;
    const bool selected = (dis->itemState & ODS_SELECTED) != 0;
    HBRUSH bg = CreateSolidBrush(selected ? GetSysColor(COLOR_HIGHLIGHT) : GetSysColor(COLOR_WINDOW));
    FillRect(dc, &rc, bg);
    DeleteObject(bg);
    if (dis->itemID == static_cast<UINT>(-1) || static_cast<int>(dis->itemID) < 0) return;

    int trigger = 0;
    const JsonValue* e = ev_selected_event();
    if (e && dis->itemData != static_cast<ULONG_PTR>(-1)) {
        const JsonValue* page = event_page_view(*e, static_cast<size_t>(dis->itemData));
        if (page && event_unique(*page, "trigger"))
            trigger = event_choice_view(page->find("trigger"), EVENT_TRIGGERS, 4, 0);
    }
    ev_draw_trigger_icon(dc, rc.left + 3, rc.top + ((rc.bottom - rc.top) - 16) / 2, event_trigger_icon(trigger));

    wchar_t text[512];
    const LRESULT n = SendMessageW(dis->hwndItem, LB_GETTEXT, dis->itemID, reinterpret_cast<LPARAM>(text));
    if (n == LB_ERR) return;
    text[n < 511 ? n : 511] = L'\0';
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, selected ? GetSysColor(COLOR_HIGHLIGHTTEXT) : GetSysColor(COLOR_WINDOWTEXT));
    RECT tr{rc.left + 24, rc.top, rc.right - 2, rc.bottom};
    HGDIOBJ old_font = SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(dis->hwndItem, WM_GETFONT, 0, 0)));
    DrawTextW(dc, text, -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    if (old_font) SelectObject(dc, old_font);
    if (dis->itemState & ODS_FOCUS) DrawFocusRect(dc, &rc);
}

LRESULT CALLBACK event_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (g.data_prompt_active) {
        const int which = msg == WM_EVENT_SELECT_EVENT ? 0 : msg == WM_EVENT_SELECT_PAGE ? 1 :
                          msg == WM_EVENT_SELECT_COMMAND ? 2 : -1;
        if (which >= 0) {
            if (g_ev.select_queued[which]) {
                g_ev.select_queued[which] = false;
                g_ev.select_delayed[which] = true;
            }
            return 0;
        }
        if (msg == WM_COMMAND) {
            if (HIWORD(wp) == LBN_SELCHANGE) {
                const int id = LOWORD(wp);
                HWND list = id == IDEV_LIST ? g_ev.list_events : id == IDEV_PAGES ? g_ev.list_pages
                           : id == IDEV_CMDS ? g_ev.list_cmds : nullptr;
                const int previous = id == IDEV_LIST ? g_ev.sel_event : id == IDEV_PAGES ? g_ev.sel_page
                                   : id == IDEV_CMDS ? g_ev.sel_cmd : -1;
                if (list) listbox_select_data(list, static_cast<LPARAM>(previous));
            }
            return 0;
        }
        if (msg == WM_CLOSE) return 0;
    }
    if (event_view_message(g_ev.view, h, msg, wp, lp)) return 0;
    switch (msg) {
        // Ein bereits synchron abgeglichener Post ist nur noch eine veraltete
        // Nachricht und darf keine weitere Auswahländerung auslösen.
        case WM_EVENT_SELECT_EVENT: if (g_ev.select_queued[0]) ev_reconcile_selection(0); return 0;
        case WM_EVENT_SELECT_PAGE: if (g_ev.select_queued[1]) ev_reconcile_selection(1); return 0;
        case WM_EVENT_SELECT_COMMAND: if (g_ev.select_queued[2]) ev_reconcile_selection(2); return 0;
        // B4: Seitenliste mit Trigger-Icon (Owner-Draw, Strings bleiben für Suche).
        case WM_MEASUREITEM: {
            LPMEASUREITEMSTRUCT mis = reinterpret_cast<LPMEASUREITEMSTRUCT>(lp);
            if (mis && mis->CtlType == ODT_LISTBOX && mis->CtlID == IDEV_PAGES) {
                mis->itemHeight = static_cast<UINT>(ev_page_row_height());
                return TRUE;
            }
            break;
        }
        case WM_DRAWITEM: {
            LPDRAWITEMSTRUCT dis = reinterpret_cast<LPDRAWITEMSTRUCT>(lp);
            if (dis && dis->CtlType == ODT_LISTBOX && dis->CtlID == IDEV_PAGES) {
                ev_draw_page_item(dis);
                return TRUE;
            }
            break;
        }
        case WM_COMMAND: {
            const int id = LOWORD(wp), code = HIWORD(wp);
            if (g_ev.syncing) return 0;
            if (id == IDEV_LIST && code == LBN_SELCHANGE) { ev_queue_selection(0); return 0; }
            if (id == IDEV_PAGES && code == LBN_SELCHANGE) { ev_queue_selection(1); return 0; }
            if (id == IDEV_CMDS && code == LBN_SELCHANGE) { ev_queue_selection(2); return 0; }
            // B4: Suchfeld filtert die Befehlsliste live (Teilstring, ohne Groß/Klein).
            if (id == IDEV_CMD_SEARCH && code == EN_CHANGE) {
                g_ev.cmd_search = control_text(g_ev.ed_cmd_search);
                ev_refresh_cmds();
                return 0;
            }
            if (id == IDEV_CETYPE && code == CBN_SELCHANGE) { ev_cmd_visibility(true); return 0; }
            if (id == IDEV_CE_SOURCE && code == CBN_SELCHANGE) { ev_cmd_visibility(); return 0; }
            // Etappe 45: Doppelklick auf einen Befehl öffnet sein XP-Einstellfenster.
            if (id == IDEV_CMDS && code == LBN_DBLCLK) {
                ev_flush_queued_selections();
                if (g_ev.sel_cmd >= 0 && static_cast<size_t>(g_ev.sel_cmd) < g_ev.refs.size()) {
                    const EventCmdRef& r = g_ev.refs[static_cast<size_t>(g_ev.sel_cmd)];
                    if (!r.header)
                        open_event_command_settings(g_ev.command_before.type, g_ev.command_before, true);
                    else if (r.insertable)
                        open_event_command_picker();   // Etappe 46: in Zweig/Leer-Slot einfügen
                }
                return 0;
            }
            // Etappe 45: Kontextmenü (Rechtsklick) Bearbeiten/Löschen/Einfügen.
            if (id == IDEV_CTX_EDIT) {
                if (g_ev.sel_cmd >= 0 && static_cast<size_t>(g_ev.sel_cmd) < g_ev.refs.size() &&
                    !g_ev.refs[static_cast<size_t>(g_ev.sel_cmd)].header)
                    open_event_command_settings(g_ev.command_before.type, g_ev.command_before, true);
                return 0;
            }
            if (id == IDEV_CTX_DEL) { ev_delete_command(); return 0; }
            if (id == IDEV_CTX_COPY) { ev_copy_command(); return 0; }
            if (id == IDEV_CTX_PASTE) { ev_paste_command(); return 0; }
            // B4: Alle Befehle der aktuellen Zweig-Ebene auswählen (Kontextmenü).
            if (id == IDEV_CTX_SELECTALL) { ev_select_all_cmds(); return 0; }
            if (id == IDEV_CTX_INS) {
                EventCommandForm f;
                f.type = static_cast<int>(SendMessageW(g_ev.cb_ce_type, CB_GETCURSEL, 0, 0));
                open_event_command_settings(f.type, f, false);
                return 0;
            }
            if (code != BN_CLICKED) return 0;
            if (!ev_flush_queued_selections()) return 0;
            if (id == IDEV_NEWPAGE)   { ev_new_page(); return 0; }
            if (id == IDEV_DELPAGE)   { ev_delete_page(); return 0; }
            if (id == IDEV_APPLY_PAGE) { ev_apply(false, true, EvCommandApply::None); return 0; }
            if (id == IDEV_NEW)      { ev_new_event(); return 0; }
            if (id == IDEV_DEL)      { ev_delete_event(); return 0; }
            if (id == IDEV_DUP)      { ev_duplicate_event(); return 0; }
            if (id == IDEV_CLOSE || id == IDCANCEL) { if (resolve_event_edits()) DestroyWindow(h); return 0; }
            if (id == IDEV_APPLY_EV) { ev_apply(true, false, EvCommandApply::None); return 0; }
            if (id == IDEV_INSERT)   { ev_insert_command(); return 0; }
            if (id == IDEV_XP_PICK)  { open_event_command_picker(); return 0; }
            if (id == IDEV_APPLYCMD) { ev_update_command(); return 0; }
            if (id == IDEV_DELCMD)   { ev_delete_command(); return 0; }
            if (id == IDEV_UP)       { ev_move_command(-1); return 0; }
            if (id == IDEV_DOWN)     { ev_move_command(+1); return 0; }
            return 0;
        }
        case WM_CONTEXTMENU: {
            // Etappe 45: Rechtsklick auf die Befehlsliste => XP-artiges Menü.
            if (reinterpret_cast<HWND>(wp) == g_ev.list_cmds && g_ev.list_cmds) {
                POINT pt{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
                POINT cp = pt; ScreenToClient(g_ev.list_cmds, &cp);
                const LRESULT hit = SendMessageW(g_ev.list_cmds, LB_ITEMFROMPOINT, 0, MAKELPARAM(cp.x, cp.y));
                if (HIWORD(hit) == 0) {
                    // B4: Rechtsklick auf einen bereits ausgewählten Befehl erhält
                    // die Mehrfachauswahl (Löschen wirkt dann auf alle).
                    if (SendMessageW(g_ev.list_cmds, LB_GETSEL, static_cast<WPARAM>(LOWORD(hit)), 0) <= 0) {
                        SendMessageW(g_ev.list_cmds, LB_SETCURSEL, LOWORD(hit), 0);
                        ev_queue_selection(2);
                        ev_flush_queued_selections();
                    }
                }
                // B4: Kopieren nur bei echtem Befehl, Einfügen nur mit Ablage.
                const bool has_cmd = g_ev.sel_cmd >= 0 && static_cast<size_t>(g_ev.sel_cmd) < g_ev.refs.size() &&
                                     !g_ev.refs[static_cast<size_t>(g_ev.sel_cmd)].header;
                const bool has_clip = g.command_clipboard.is_obj();
                HMENU menu = CreatePopupMenu();
                AppendMenuW(menu, MF_STRING, IDEV_CTX_EDIT, L"Bearbeiten…");
                AppendMenuW(menu, MF_STRING, IDEV_CTX_INS, L"Einfügen…");
                AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(menu, MF_STRING | (has_cmd ? 0 : MF_GRAYED), IDEV_CTX_COPY, L"Kopieren");
                AppendMenuW(menu, MF_STRING | (has_clip ? 0 : MF_GRAYED), IDEV_CTX_PASTE, L"Aus Zwischenablage einfügen");
                AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(menu, MF_STRING, IDEV_CTX_SELECTALL, L"Alle auswählen\tStrg+A");
                AppendMenuW(menu, MF_STRING, IDEV_CTX_DEL, L"Löschen");
                TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, h, nullptr);
                DestroyMenu(menu);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            if (resolve_event_editor()) DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            if (g_ev.win == h) g_ev.view.ready = false;
            return 0;
        case WM_NCDESTROY:
            if (g_ev.win == h) {
                event_view_dispose(g_ev.view);
                g_ev = EventDlgState{};
            }
            break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void open_event_editor() {
    if (g_ev.win) {
        event_view_fit_existing(g_ev.win);
        SetForegroundWindow(g_ev.win);
        event_view_reveal(g_ev.view, g_ev.win, GetFocus());
        return;
    }
    // F2 schützt den umgekehrten Weg ebenfalls. Sonst könnte ein bereits
    // offenes F2 beim Übernehmen während F6 den JSON-Baum verschieben.
    if (g.props_dlg) {
        MessageBoxW(g.main, L"Bitte zuerst den Karten-Dialog schließen, bevor der Event-Editor geöffnet wird.",
                    L"Event-Editor", MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (g.cur_map < 0) return;
    cancel_object_drag();
    g_ev = EventDlgState{};
    g_ev.syncing = true;

    WNDCLASSW wc{};
    wc.lpfnWndProc = event_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorEventDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    // Die ursprüngliche Formularfläche wird DPI-gerecht skaliert, das äußere
    // Fenster aber auf die Arbeitsfläche des aktuellen Monitors begrenzt.
    // Bei Platzmangel bleiben beide Fenster-Scrollleisten und Tab-Navigation.
    // Kein WS_CLIPCHILDREN: Die transparenten Gruppenboxen brauchen den vom
    // Elternfenster gezeichneten Hintergrund auch beim Verschieben.
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME |
                        WS_HSCROLL | WS_VSCROLL;
    const DWORD ex_style = WS_EX_DLGMODALFRAME;
    UINT dpi = GetDpiForWindow(g.main);
    if (!dpi) dpi = EVENT_LAYOUT_DPI;
    const EventLayoutRect bounds = event_view_initial_rect(g.main, style, ex_style, dpi);
    g_ev.win = CreateWindowExW(ex_style, L"RuneEditorEventDlg", L"Event-Editor", style,
                               bounds.left, bounds.top,
                               event_layout_int(static_cast<std::int64_t>(bounds.right) - bounds.left),
                               event_layout_int(static_cast<std::int64_t>(bounds.bottom) - bounds.top),
                               g.main, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!g_ev.win) { g_ev = EventDlgState{}; return; }
    event_view_init(g_ev.view, dpi, g.font);

    // Linke Spalte: Event-Liste + Seiten (Etappe 18g)
    ev_label(L"EVENTS", 12, 8, 200);
    g_ev.list_events = ev_control(L"ListBox", nullptr,
                                  WS_VSCROLL | WS_BORDER | LBS_NOTIFY | LBS_HASSTRINGS,
                                  12, 30, 280, 330, IDEV_LIST);
    ev_control(L"Button", L"Neu", BS_PUSHBUTTON, 12, 366, 88, 28, IDEV_NEW);
    ev_control(L"Button", L"Löschen", BS_PUSHBUTTON, 106, 366, 88, 28, IDEV_DEL);
    ev_control(L"Button", L"Duplizieren", BS_PUSHBUTTON, 200, 366, 92, 28, IDEV_DUP);

    ev_label(L"SEITEN (höchste erfüllte gewinnt)", 12, 402, 280);
    g_ev.list_pages = ev_control(L"ListBox", nullptr,
                                 WS_VSCROLL | WS_BORDER | LBS_NOTIFY | LBS_HASSTRINGS | LBS_OWNERDRAWFIXED,
                                 12, 424, 280, 130, IDEV_PAGES);
    ev_control(L"Button", L"Neue Seite", BS_PUSHBUTTON, 12, 560, 136, 28, IDEV_NEWPAGE);
    ev_control(L"Button", L"Seite löschen", BS_PUSHBUTTON, 156, 560, 136, 28, IDEV_DELPAGE);
    g_ev.lbl_status = ev_control(L"Static", L"", 0, 12, 600, 280, 36, 0);
    ev_control(L"Button", L"Schließen", BS_PUSHBUTTON, 12, 640, 280, 30, IDEV_CLOSE);

    // Rechte Seite oben: Event-Eigenschaften (Trigger steht jetzt pro Seite)
    ev_control(L"Button", L"Event-Eigenschaften", BS_GROUPBOX, 304, 12, 684, 80, 0);
    ev_label(L"ID", 316, 38, 24);
    g_ev.ed_id = ev_control(L"Edit", nullptr, WS_BORDER | ES_READONLY,
                            342, 34, 52, 24, IDEV_ID);
    ev_label(L"Name", 406, 38, 40);
    g_ev.ed_name = ev_control(L"Edit", nullptr, WS_BORDER | ES_LEFT,
                              450, 34, 180, 24, IDEV_NAME);

    ev_label(L"X", 316, 68, 16);
    g_ev.ed_x = ev_control(L"Edit", nullptr, WS_BORDER | ES_RIGHT,
                           334, 64, 70, 24, IDEV_X);
    ev_label(L"Z", 416, 68, 16);
    g_ev.ed_z = ev_control(L"Edit", nullptr, WS_BORDER | ES_RIGHT,
                           434, 64, 70, 24, IDEV_Z);
    ev_label(L"Radius", 516, 68, 54);
    g_ev.ed_radius = ev_control(L"Edit", nullptr, WS_BORDER | ES_RIGHT,
                                574, 64, 62, 24, IDEV_RADIUS);
    ev_control(L"Button", L"Event übernehmen", BS_PUSHBUTTON,
               740, 62, 190, 28, IDEV_APPLY_EV);

    // Etappe 18g: Gruppenbox der aktuellen Seite (Trigger + Bedingungen)
    ev_control(L"Button", L"Seite", BS_GROUPBOX, 304, 100, 684, 124, 0);
    ev_label(L"Trigger", 316, 128, 50);
    g_ev.cb_trigger = ev_control(L"ComboBox", nullptr,
                                 CBS_DROPDOWNLIST | WS_VSCROLL,
                                 372, 124, 110, 200, IDEV_TRIGGER);
    for (const wchar_t* t : EV_TRIGGERS) {
        SendMessageW(g_ev.cb_trigger, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(t));
    }
    ev_label(L"Schalter", 496, 128, 56);
    g_ev.ed_cswitch = ev_control(L"Edit", nullptr, WS_BORDER | ES_LEFT,
                                 556, 124, 120, 24, IDEV_CSWITCH);
    g_ev.cb_cswval = ev_control(L"ComboBox", nullptr, CBS_DROPDOWNLIST | WS_VSCROLL,
                                682, 124, 60, 180, IDEV_CSWVAL);
    SendMessageW(g_ev.cb_cswval, CB_ADDSTRING, 0,
                 reinterpret_cast<LPARAM>(L"an"));
    SendMessageW(g_ev.cb_cswval, CB_ADDSTRING, 0,
                 reinterpret_cast<LPARAM>(L"aus"));
    SendMessageW(g_ev.cb_cswval, CB_SETCURSEL, 0, 0);

    // Etappe 19d: Self-Switch-Bedingung (XP) rechts daneben. Erstes Item
    // ("keins") = Bedingung aus; A-D wählt den Buchstaben des Events.
    ev_label(L"Self-Switch", 748, 128, 76);
    g_ev.cb_cself = ev_control(L"ComboBox", nullptr, CBS_DROPDOWNLIST | WS_VSCROLL,
                               828, 124, 68, 180, IDEV_CSELF);
    for (const wchar_t* b : { L"keins", L"A", L"B", L"C", L"D" }) {
        SendMessageW(g_ev.cb_cself, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(b));
    }
    SendMessageW(g_ev.cb_cself, CB_SETCURSEL, 0, 0);
    g_ev.cb_cselfval = ev_control(L"ComboBox", nullptr, CBS_DROPDOWNLIST | WS_VSCROLL,
                                  902, 124, 60, 180, IDEV_CSELFVAL);
    SendMessageW(g_ev.cb_cselfval, CB_ADDSTRING, 0,
                 reinterpret_cast<LPARAM>(L"an"));
    SendMessageW(g_ev.cb_cselfval, CB_ADDSTRING, 0,
                 reinterpret_cast<LPARAM>(L"aus"));
    SendMessageW(g_ev.cb_cselfval, CB_SETCURSEL, 0, 0);

    ev_label(L"Variable", 316, 158, 56);
    g_ev.ed_cvar = ev_control(L"Edit", nullptr, WS_BORDER | ES_LEFT,
                              376, 154, 110, 24, IDEV_CVAR);
    g_ev.cb_cvop = ev_control(L"ComboBox", nullptr, CBS_DROPDOWNLIST | WS_VSCROLL,
                              492, 154, 60, 180, IDEV_CVOP);
    for (const wchar_t* o : EV_OPS) {
        SendMessageW(g_ev.cb_cvop, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(o));
    }
    SendMessageW(g_ev.cb_cvop, CB_SETCURSEL, 0, 0);
    ev_label(L"Wert", 558, 158, 36);
    g_ev.ed_cvval = ev_control(L"Edit", nullptr, WS_BORDER | ES_RIGHT,
                               596, 154, 70, 24, IDEV_CVVAL);
    ev_control(L"Button", L"Seite übernehmen", BS_PUSHBUTTON,
               740, 150, 190, 28, IDEV_APPLY_PAGE);

    // Befehlsliste + Formular (arbeitet auf der gewählten Seite)
    ev_control(L"Button", L"Befehle", BS_GROUPBOX, 304, 232, 684, 458, 0);
    // B4: Suchfeld filtert die Befehlsliste (Teilstring, ohne Groß/Klein).
    g_ev.ed_cmd_search = ev_control(L"Edit", nullptr, WS_BORDER | ES_LEFT | ES_AUTOHSCROLL,
                                    316, 252, 660, 22, IDEV_CMD_SEARCH);
    SendMessageW(g_ev.ed_cmd_search, EM_SETCUEBANNER, 0,
                 reinterpret_cast<LPARAM>(L"Befehle durchsuchen (Filter)…"));
    // B4: Mehrfachauswahl (Strg/Klick, Umschalt+Klick) für Löschen/Umsortieren.
    g_ev.list_cmds = ev_control(L"ListBox", nullptr,
                                WS_VSCROLL | WS_BORDER | LBS_NOTIFY | LBS_HASSTRINGS | LBS_EXTENDEDSEL,
                                316, 278, 660, 204, IDEV_CMDS);
    SetWindowSubclass(g_ev.list_cmds, ev_cmds_subclass, 1, 0);   // B4: Drag-Umsortieren

    ev_label(L"Befehlstyp:", 316, 494, 110);
    g_ev.cb_ce_type = ev_control(L"ComboBox", nullptr,
                                 CBS_DROPDOWNLIST | WS_VSCROLL,
                                 424, 490, 176, 220, IDEV_CETYPE);
    // Etappe 44: XP-Befehlsauswahl mit drei Registerkarten (90 Befehle).
    ev_control(L"Button", L"XP\u2026", BS_PUSHBUTTON, 606, 488, 64, 28, IDEV_XP_PICK);
    for (const wchar_t* t : EV_TYPE_LABELS) {
        SendMessageW(g_ev.cb_ce_type, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(t));
    }
    SendMessageW(g_ev.cb_ce_type, CB_SETCURSEL, 0, 0);
    g_ev.lbl_insert = ev_control(L"Static", L"Ziel: Wurzel", 0,
                                 686, 494, 180, 20, IDEV_L_INSERT);
    ev_control(L"Button", L"Einfügen", BS_PUSHBUTTON, 872, 488, 104, 28, IDEV_INSERT);

    g_ev.lbl_name = ev_control(L"Static", L"Name", 0, 316, 524, 105, 20, IDEV_L_NAME);
    g_ev.ed_ce_name = ev_control(L"Edit", nullptr, WS_BORDER | ES_LEFT,
                                 424, 520, 220, 24, IDEV_CE_NAME);
    g_ev.lbl_val1 = ev_control(L"Static", L"Wert", 0, 654, 524, 106, 20, IDEV_L_VAL1);
    g_ev.ed_ce_val1 = ev_control(L"Edit", nullptr, WS_BORDER | ES_RIGHT,
                                 764, 520, 172, 24, IDEV_CE_VAL1);

    g_ev.lbl_val2 = ev_control(L"Static", L"Add", 0, 316, 554, 105, 20, IDEV_L_VAL2);
    g_ev.ed_ce_val2 = ev_control(L"Edit", nullptr, WS_BORDER | ES_RIGHT,
                                 424, 550, 100, 24, IDEV_CE_VAL2);
    g_ev.cb_ce_op = ev_control(L"ComboBox", nullptr, CBS_DROPDOWNLIST | WS_VSCROLL,
                               528, 550, 70, 180, IDEV_CE_OP);
    for (const wchar_t* o : EV_OPS) {
        SendMessageW(g_ev.cb_ce_op, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(o));
    }
    SendMessageW(g_ev.cb_ce_op, CB_SETCURSEL, 0, 0);
    g_ev.lbl_val3 = ev_control(L"Static", L"Yaw (Radiant)", 0, 606, 554, 90, 20, IDEV_L_VAL3);
    g_ev.ed_ce_val3 = ev_control(L"Edit", nullptr, WS_BORDER | ES_RIGHT,
                                 698, 550, 70, 24, IDEV_CE_VAL3);
    g_ev.cb_ce_bool = ev_control(L"ComboBox", nullptr, CBS_DROPDOWNLIST | WS_VSCROLL,
                                 776, 550, 90, 180, IDEV_CE_BOOL);
    SendMessageW(g_ev.cb_ce_bool, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"an"));
    SendMessageW(g_ev.cb_ce_bool, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"aus"));
    SendMessageW(g_ev.cb_ce_bool, CB_SETCURSEL, 0, 0);
    // XP-Operand: Quellen bei `variable` sowie const/variable bei Heldenwerten.
    g_ev.cb_ce_source = ev_control(L"ComboBox", nullptr, CBS_DROPDOWNLIST | WS_VSCROLL,
                                   600, 550, 88, 180, IDEV_CE_SOURCE);
    g_ev_source_mode = -1;
    ev_source_combo_mode(false);

    g_ev.lbl_text = ev_control(L"Static", L"Zeilen (eine pro Zeile)", 0,
                               316, 582, 620, 20, IDEV_L_TEXT);
    g_ev.ed_ce_text = ev_control(L"Edit", nullptr,
                                 WS_BORDER | WS_VSCROLL | ES_LEFT | ES_MULTILINE |
                                 ES_AUTOVSCROLL | ES_WANTRETURN,
                                 316, 602, 620, 50, IDEV_CE_TEXT);

    ev_control(L"Button", L"Befehl übernehmen", BS_PUSHBUTTON,
               686, 660, 250, 28, IDEV_APPLYCMD);
    ev_control(L"Button", L"Befehl löschen", BS_PUSHBUTTON,
               316, 660, 150, 28, IDEV_DELCMD);
    ev_control(L"Button", L"Hoch", BS_PUSHBUTTON, 476, 660, 96, 28, IDEV_UP);
    ev_control(L"Button", L"Runter", BS_PUSHBUTTON, 580, 660, 96, 28, IDEV_DOWN);

    // Lange Eingaben nicht am Win32-Standardlimit abschneiden. Noch längere
    // Bestandsdaten werden durch den Rücklesevergleich feldweise geschützt.
    for (HWND field : {g_ev.ed_name, g_ev.ed_x, g_ev.ed_z, g_ev.ed_radius,
                       g_ev.ed_cswitch, g_ev.ed_cvar, g_ev.ed_cvval,
                       g_ev.ed_ce_name, g_ev.ed_ce_val1, g_ev.ed_ce_val2,
                       g_ev.ed_ce_val3, g_ev.ed_ce_text})
        SendMessageW(field, EM_SETLIMITTEXT, 1000000, 0);
    // Ein fehlendes oder ungültiges events wird beim Öffnen nicht angelegt.
    JsonValue* evs = ev_events();
    g_ev.sel_event = evs && !evs->arr.empty() ? 0 : -1;
    g_ev.sel_page = 0;
    g_ev.sel_cmd = -1;
    ev_refresh();
    g_ev.syncing = false;
    g_ev.view.ready = true;
    event_view_update(g_ev.view, g_ev.win);

    tooltip_attach(g_ev.win);   // B9
    ShowWindow(g_ev.win, SW_SHOW);
    SetForegroundWindow(g_ev.win);
}

void open_event_at(int index) {
    if (index < 0 || !map_marker_item(g.map_root, MapMarkerKind::Event, static_cast<size_t>(index))) return;
    const MapMarkerSelection target = map_marker_select(g.map_root, MapMarkerKind::Event,
                                                         static_cast<size_t>(index), g.map_epoch);
    if (g_ev.win && !resolve_event_editor()) return;
    if (!map_marker_same(target, g.map_root, MapMarkerKind::Event, static_cast<size_t>(index), g.map_epoch)) return;
    open_event_editor();
    if (!g_ev.win || !map_marker_same(target, g.map_root, MapMarkerKind::Event,
                                      static_cast<size_t>(index), g.map_epoch)) return;
    g_ev.sel_event = index;
    g_ev.sel_page = 0;
    g_ev.sel_cmd = -1;
    ev_refresh();
    SetForegroundWindow(g_ev.win);
    SetFocus(g_ev.list_events);
}

// B8: Sprung aus der F10-Problemliste zum Auslöser. Objekt -> Auswahl in der
// Objektliste; Event -> F6 mit Seite und Oberbefehl. Funde ohne Ziel (Terrain,
// Begegnungen, Karten-Ebene) tun nichts. open_event_at/select_object lösen
// vorher offene Eingaben auf, damit keine unbestätigte Änderung verloren geht.
static void pb_jump_to(const EditorIssue& is) {
    if (is.loc.object >= 0) {
        select_object(is.loc.object);
        SetForegroundWindow(g.main);
        return;
    }
    if (is.loc.event < 0) return;
    open_event_at(is.loc.event);
    if (!g_ev.win) return;
    if (is.loc.page >= 0) g_ev.sel_page = is.loc.page;
    g_ev.sel_cmd = -1;
    ev_reset_cmd_search();   // ein aktiver Filter darf den Zielbefehl nicht ausblenden
    ev_refresh();
    if (is.loc.command >= 0) {
        for (size_t i = 0; i < g_ev.refs.size(); ++i) {
            const EventCmdRef& r = g_ev.refs[i];
            if (!r.header && r.index == is.loc.command && r.path.empty()) {
                g_ev.sel_cmd = static_cast<int>(i);
                break;
            }
        }
        ev_refresh_cmds();
        ev_load_cmd_form();
    }
    SetForegroundWindow(g_ev.win);
    SetFocus(g_ev.list_cmds);
}

void close_event_editor() {
    if (g_ev.win) DestroyWindow(g_ev.win);
}

bool event_editor_open() {
    return g_ev.win && IsWindow(g_ev.win);
}

bool event_editor_focused() {
    if (!g_ev.win) return false;
    HWND fg = GetForegroundWindow();
    return fg == g_ev.win || (fg && IsChild(g_ev.win, fg));
}

#include "editor/placement_dialog.h"

// Etappe 34: Marker-Ziehen ist gesperrt, solange F5 auf einer Kartenkopie arbeitet.
bool placement_dialog_open() { return g_pl.win != nullptr; }

// ------------------------------------------------------------
//  B4: Rechtsklick-Kontextmenü für Event-/NPC-Marker auf der Karte.
//  Die Entscheidung, welche Einträge aktiv sind, liegt portabel in
//  map_context_actions (map_interaction.h); hier nur die Win32-Umsetzung.
// ------------------------------------------------------------

// Neues Event an der getroffenen Bodenstelle (wie der Doppelklick in der
// Ereignisebene): F6 öffnen, Hover setzen, den getesteten Weg gehen.
void context_new_event_from_template_at(const math::Vec3& hit, EventTemplateKind kind) {
    if (g.layer != EditorLayer::Events) return;
    cancel_object_drag();
    if (!event_editor_open()) open_event_editor();
    if (!event_editor_open()) return;   // Dialog verweigert (z. B. offene Rückfrage)
    g.hover_pos = hit;
    g.hover_valid = true;
    if (!ev_new_event_from_template(kind)) return;
    status_mode((std::wstring(L"Event-Vorlage angelegt: ") + utf8_to_wide(event_template_label(kind)) +
                 L" — im Event-Editor bearbeiten").c_str());
}

void context_new_event_at(const math::Vec3& hit) {
    context_new_event_from_template_at(hit, EventTemplateKind::Blank);
}

// Event aus der Zwischenablage an der Bodenstelle einfügen: neue ID, freier
// Name, Zielposition; Seiten/Befehle bleiben. Ein Undo-Schritt für alles.
void context_paste_event_at(const math::Vec3& hit) {
    if (!g.event_clipboard.has_value()) return;
    if (!resolve_event_editor()) return;   // offene F6-Eingaben erst klären
    if (!g.map_root.is_obj() || !event_unique(g.map_root, "events")) {
        status_mode(L"events ist mehrfach vorhanden — Einfügen nicht möglich"); return;
    }
    JsonValue* events = g.map_root.find("events");
    if (events && !events->is_arr()) {
        status_mode(L"events ist keine Liste — Einfügen nicht möglich"); return;
    }
    const float snap = active_grid();
    const double x = snap > 0.0f ? std::round(static_cast<double>(hit.x) / snap) * snap : hit.x;
    const double z = snap > 0.0f ? std::round(static_cast<double>(hit.z) / snap) * snap : hit.z;
    const int id = event_next_id(g.map_root);
    if (id <= 0) { status_mode(L"Keine freie Event-ID gefunden"); return; }
    const EventEdit edit = event_paste_prepare(g.event_clipboard.event, id, &g.map_root, x, z);
    if (!edit.ok) { status_mode(L"Einfügen fehlgeschlagen — die Ablage ist ungültig"); return; }
    push_undo("Event eingefügt");
    if (!events) {
        events = &g.map_root.set("events", JsonValue::make_arr());
        g.objects = g.map_root.find("objects");
    }
    events->arr.push_back(edit.value);
    g.dirty = true;
    if (!event_editor_open()) open_event_editor();
    if (event_editor_open()) {
        g_ev.sel_event = static_cast<int>(events->arr.size()) - 1;
        g_ev.sel_page = 0; g_ev.sel_cmd = -1;
        ev_refresh();
    }
    update_title();
    status_mode(L"Event aus der Zwischenablage eingefügt (Strg+Z nimmt es zurück)");
}

// Marker (Event/NPC/Schild) mit Rückfrage und einem Undo-Schritt löschen.
void context_delete_marker(MapMarkerKind kind, std::size_t index) {
    if (!map_marker_item(g.map_root, kind, index)) return;
    if (!resolve_event_editor()) return;   // offene F6-Eingaben erst klären
    if (!map_marker_item(g.map_root, kind, index)) return;   // noch vorhanden?
    const wchar_t* what = kind == MapMarkerKind::Npc ? L"Diesen NPC/dieses Schild" : L"Dieses Event";
    const std::wstring message = std::wstring(what) +
        L" wirklich löschen?\r\nAuch enthaltene Befehle, Zweige und Zusatzdaten gehen verloren. Strg+Z nimmt es zurück.";
    if (data_prompt(g.main, message.c_str(), L"Löschen bestätigen",
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    // F6 schließen, damit seine Auswahl nicht auf ein gelöschtes Event zeigt.
    if (event_editor_open()) close_event_editor();
    JsonValue* arr = g.map_root.find(kind == MapMarkerKind::Npc ? "npcs" : "events");
    if (!arr || !arr->is_arr() || index >= arr->arr.size()) return;
    push_undo("Event/NPC gelöscht");
    arr->arr.erase(arr->arr.begin() + static_cast<std::ptrdiff_t>(index));
    g.marker_selection = {};
    g.dirty = true;
    sync_object_list();
    update_title();
    status_mode(kind == MapMarkerKind::Npc ? L"NPC/Schild gelöscht (Strg+Z nimmt es zurück)"
                                           : L"Event gelöscht (Strg+Z nimmt es zurück)");
}

// B2: Bearbeiten-Menü — wirkt auf den aktuell gewählten Karten-Marker (Event/
// NPC). Ausschneiden/Kopieren/Löschen brauchen eine gültige Auswahl, Einfügen
// eine gefüllte Ablage; die Menüeinträge werden entsprechend aktiviert.
bool edit_selected_marker(MapMarker& out) {
    if (g.marker_selection.kind == MapMarkerKind::None || g.marker_selection.map_epoch != g.map_epoch) return false;
    if (!map_marker_same(g.marker_selection, g.map_root, g.marker_selection.kind, g.marker_selection.index, g.map_epoch)) return false;
    return map_marker_read(g.map_root, g.marker_selection.kind, g.marker_selection.index, out);
}

void edit_copy_marker() {
    MapMarker m;
    if (!edit_selected_marker(m)) { status_mode(L"Kopieren: kein Event/NPC gewählt"); return; }
    const JsonValue* item = map_marker_item(g.map_root, g.marker_selection.kind, g.marker_selection.index);
    if (item && event_clipboard_copy(g.event_clipboard, *item)) {
        g.area_clipboard.clear(); // die zuletzt kopierte Auswahl hat Vorrang
        status_mode(L"Event/NPC kopiert — Einfügen über Bearbeiten oder Rechtsklick");
    }
}

void edit_cut_marker() {
    MapMarker m;
    if (!edit_selected_marker(m)) { status_mode(L"Ausschneiden: kein Event/NPC gewählt"); return; }
    const JsonValue* item = map_marker_item(g.map_root, g.marker_selection.kind, g.marker_selection.index);
    if (!item || !event_clipboard_copy(g.event_clipboard, *item)) return;
    g.area_clipboard.clear();
    context_delete_marker(g.marker_selection.kind, g.marker_selection.index);
}

void edit_paste_marker() {
    if (!g.event_clipboard.has_value()) { status_mode(L"Einfügen: Zwischenablage leer"); return; }
    math::Vec3 hit = g.hover_valid ? g.hover_pos : math::Vec3{0, 0, 0};
    MapMarker m;
    if (!g.hover_valid && edit_selected_marker(m))
        hit = math::Vec3{static_cast<float>(m.x), 0, static_cast<float>(m.z)};
    context_paste_event_at(hit);
}

void edit_delete_marker() {
    MapMarker m;
    if (!edit_selected_marker(m)) { status_mode(L"Löschen: kein Event/NPC gewählt"); return; }
    context_delete_marker(g.marker_selection.kind, g.marker_selection.index);
}

// B2: Aktivierung der Bearbeiten-Einträge beim Öffnen des Menüs.
void edit_menu_update() {
    if (!g.menu_edit) return;
    MapMarker m;
    const bool has_sel = edit_selected_marker(m) || !g.area_selection.empty();
    const bool has_clip = g.event_clipboard.has_value() || g.area_clipboard.has_value();
    EnableMenuItem(g.menu_edit, ID_MENU_EDIT_UNDO, MF_BYCOMMAND | (g.undo.undo.empty() ? MF_GRAYED : MF_ENABLED));
    EnableMenuItem(g.menu_edit, ID_MENU_EDIT_REDO, MF_BYCOMMAND | (g.undo.redo.empty() ? MF_GRAYED : MF_ENABLED));
    EnableMenuItem(g.menu_edit, ID_MENU_EDIT_CUT, MF_BYCOMMAND | (has_sel ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(g.menu_edit, ID_MENU_EDIT_COPY, MF_BYCOMMAND | (has_sel ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(g.menu_edit, ID_MENU_EDIT_PASTE, MF_BYCOMMAND | (has_clip ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(g.menu_edit, ID_MENU_EDIT_DELETE, MF_BYCOMMAND | (has_sel ? MF_ENABLED : MF_GRAYED));
}

void show_marker_context(HWND h, POINT screen, const MapMarker* marker, bool ground, const math::Vec3& hit) {
    if (!g.ctx_event || g.data_prompt_active || g.props_dlg) return;
    MapMarkerSelection sel;
    if (marker) {
        sel = map_marker_select(g.map_root, marker->kind, marker->index, g.map_epoch);
        g.marker_selection = sel;
    }
    MapContextState st;
    st.marker_hit = marker != nullptr;
    st.marker_is_event = marker && marker->kind == MapMarkerKind::Event;
    st.ground = ground;
    st.events_layer = g.layer == EditorLayer::Events;
    st.clipboard_has_event = g.event_clipboard.has_value();
    const MapContextActions a = map_context_actions(st);
    EnableMenuItem(g.ctx_event, ID_CTX_EDIT, MF_BYCOMMAND | (a.edit ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(g.ctx_event, ID_CTX_COPY, MF_BYCOMMAND | (a.copy ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(g.ctx_event, ID_CTX_DEL, MF_BYCOMMAND | (a.del ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(g.ctx_event, ID_CTX_NEW, MF_BYCOMMAND | (a.neu ? MF_ENABLED : MF_GRAYED));
    for (int template_id = 0; template_id < 4; ++template_id)
        EnableMenuItem(g.ctx_event, ID_CTX_TEMPLATE_BASE + template_id,
                       MF_BYCOMMAND | (a.neu ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(g.ctx_event, ID_CTX_PASTE, MF_BYCOMMAND | (a.paste ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(g.ctx_event, ID_CTX_PLAYER_START, MF_BYCOMMAND | (a.start ? MF_ENABLED : MF_GRAYED));
    const std::uint64_t epoch = g.map_epoch, project = g.project_epoch;
    const UINT cmd = TrackPopupMenu(g.ctx_event, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
                                    screen.x, screen.y, 0, g.main, nullptr);
    if (!cmd || epoch != g.map_epoch || project != g.project_epoch || g.data_prompt_active || g.props_dlg) return;
    // Marker-Aktionen prüfen das Ziel nach der Menü-Auswahl erneut (die Karte
    // kann sich während des Menüs geändert haben).
    if (cmd == ID_CTX_EDIT || cmd == ID_CTX_COPY || cmd == ID_CTX_DEL) {
        if (!marker || !map_marker_same(sel, g.map_root, marker->kind, marker->index, g.map_epoch)) return;
    }
    if (cmd == ID_CTX_EDIT) {
        open_marker_editor(marker->kind == MapMarkerKind::Npc ? EventNpcKind::Npc : EventNpcKind::Event,
                           marker->index);
    } else if (cmd == ID_CTX_COPY) {
        const JsonValue* item = map_marker_item(g.map_root, marker->kind, marker->index);
        if (item && event_clipboard_copy(g.event_clipboard, *item)) {
            g.area_clipboard.clear();
            status_mode(L"Event kopiert — Rechtsklick auf freien Boden zum Einfügen");
        }
    } else if (cmd == ID_CTX_DEL) {
        context_delete_marker(marker->kind, marker->index);
    } else if (cmd == ID_CTX_NEW && ground) {
        context_new_event_at(hit);
    } else if (cmd >= ID_CTX_TEMPLATE_BASE && cmd < ID_CTX_TEMPLATE_BASE + 4 && ground) {
        context_new_event_from_template_at(hit,
            static_cast<EventTemplateKind>(static_cast<int>(cmd - ID_CTX_TEMPLATE_BASE) + 1));
    } else if (cmd == ID_CTX_PASTE && ground) {
        context_paste_event_at(hit);
    } else if (cmd == ID_CTX_PLAYER_START && ground) {
        set_project_start_at(hit);
    }
}

// RGSS-/Ruby-Projektscripts, Zeilennummern und sichere Dateitransaktionen.
#include "editor/script_dialog_win.h"
// B6: Trefferliste der globalen Suche — braucht g_sc und sc_jump_to_hit.
#include "editor/script_search_win.h"
// B8: Backtrace-Fenster — braucht g_sc, sc_show_script, sc_mark_error_line.
#include "editor/script_backtrace_win.h"

// ============================================================================
//  Etappe 17f: Materialbase + Import-Dialog (moduslos)
// ============================================================================
enum {
    IDMA_LIST    = 7001,
    IDMA_IMPORT  = 7002,
    IDMA_DEL     = 7003,
    IDMA_APPLY   = 7004,
    IDMA_CLEAR   = 7005,
    IDMA_CLOSE   = 7006,
    IDMA_TILE    = 7010,
    IDMA_TILESET = 7011,
    IDMA_INFO    = 7012,
    IDMA_STATUS  = 7013,
};

struct MaterialDlgState {
    HWND win = nullptr;
    HWND list = nullptr;
    HWND ed_tile = nullptr;
    HWND lbl_info = nullptr;
    HWND lbl_status = nullptr;
    std::vector<std::string> names;
    std::string sel;
    std::string tile_before;
    bool tile_editable = false;
    bool indices_safe = true;
};

static MaterialDlgState g_md;

void ma_status(const std::string& text) {
    if (g_md.lbl_status) ev_set_text(g_md.lbl_status, text);
}

void ma_refresh_info() {
    if (!g_md.win) return;
    const MaterialInfo* m = g_md.sel.empty() ? nullptr : mat_find(g_md.sel);
    const bool has_sel = g_md.indices_safe && !g_md.sel.empty();
    const bool is_imported = g_md.indices_safe && m != nullptr;

    EnableWindow(GetDlgItem(g_md.win, IDMA_TILE), is_imported && g_material_writable ? TRUE : FALSE);
    EnableWindow(GetDlgItem(g_md.win, IDMA_TILESET), is_imported && g_material_writable ? TRUE : FALSE);
    EnableWindow(GetDlgItem(g_md.win, IDMA_DEL), is_imported && g_material_writable ? TRUE : FALSE);
    g_md.tile_before.clear();
    g_md.tile_editable = false;
    EnableWindow(GetDlgItem(g_md.win, IDMA_APPLY),
                 (has_sel && g.sel_obj >= 0) ? TRUE : FALSE);
    EnableWindow(GetDlgItem(g_md.win, IDMA_CLEAR), g.sel_obj >= 0 ? TRUE : FALSE);

    if (!has_sel) {
        ev_set_text(g_md.lbl_info,
                    "Kein Material ausgewählt.\n\nLinks eine Textur anklicken.");
        SetWindowTextW(g_md.ed_tile, L"");
        return;
    }
    if (is_imported) {
        std::string info = "Importiert: " + m->name + "\n" +
                           "Datei: textures\\" + m->file + "\n" +
                           "Grösse: " + std::to_string(m->w) + " x " +
                           std::to_string(m->h) + " Pixel\n" +
                           "Quelle: " + m->source;
        if (!m->tile_valid) info += "\nKachelwert ungültig; ein Ersatz erfordert Bestätigung.";
        ev_set_text(g_md.lbl_info, info);
        if (m->tile_valid) {
            const JsonValue* list = material_array(g_material_document);
            const JsonValue* original = list && m->document_index < list->arr.size()
                ? list->arr[m->document_index].find("tile") : nullptr;
            g_md.tile_before = original ? json_write(*original) : "2.0";
            if (!g_md.tile_before.empty() && g_md.tile_before.back() == '\n') g_md.tile_before.pop_back();
        }
        ev_set_text(g_md.ed_tile, g_md.tile_before);
        std::string displayed;
        g_md.tile_editable = g_material_writable && control_text_strict(g_md.ed_tile, displayed) &&
                             displayed == g_md.tile_before;
        EnableWindow(g_md.ed_tile, g_md.tile_editable ? TRUE : FALSE);
        EnableWindow(GetDlgItem(g_md.win, IDMA_TILESET), g_md.tile_editable ? TRUE : FALSE);
    } else {
        ev_set_text(g_md.lbl_info,
                    "Prozedurale Textur (fest eingebaut):\n" + g_md.sel +
                    "\n\nKann nur als Objekt-Material verwendet werden.");
        SetWindowTextW(g_md.ed_tile, L"");
    }
}

void ma_refresh_list() {
    if (!g_md.list) return;
    g_md.names = mat_all_names();
    SendMessageW(g_md.list, LB_RESETCONTENT, 0, 0);
    g_md.indices_safe = true;
    LRESULT select = LB_ERR;
    for (std::size_t i = 0; i < g_md.names.size(); ++i) {
        const bool imported = mat_find(g_md.names[i]) != nullptr;
        const std::wstring line = utf8_to_wide(g_md.names[i]) +
                                  (imported ? L"  (importiert)" : L"");
        const LRESULT row = SendMessageW(g_md.list, LB_ADDSTRING, 0,
                                         reinterpret_cast<LPARAM>(line.c_str()));
        if (row == LB_ERR || row == LB_ERRSPACE ||
            SendMessageW(g_md.list, LB_SETITEMDATA, static_cast<WPARAM>(row), static_cast<LPARAM>(i)) == LB_ERR) {
            g_md.indices_safe = false;
            continue;
        }
        if (g_md.names[i] == g_md.sel) select = row;
    }
    if (g_md.indices_safe && select != LB_ERR) SendMessageW(g_md.list, LB_SETCURSEL, static_cast<WPARAM>(select), 0);
    ma_refresh_info();
    if (!g_md.indices_safe) ma_status("Materialliste unvollständig; Auswahl gesperrt. Bitte F3 erneut öffnen.");
}

void ma_apply_tile() {
    const MaterialInfo* selected = mat_find(g_md.sel);
    if (!selected || !selected->imported || !g_md.tile_editable || !g_material_writable) return;
    const std::string name = selected->name;
    const std::size_t index = selected->document_index;
    const bool old_valid = selected->tile_valid;
    const std::uint64_t epoch = g.project_epoch;
    std::string text;
    if (!control_text_strict(g_md.ed_tile, text)) { ma_status("Kachelwert nicht lesbar"); return; }
    if (text == g_md.tile_before) { ma_status("Kachel unverändert"); return; }
    JsonValue number;
    if (!database_decimal(text, number) || !world::terrain_valid_tile(number.number())) {
        ma_status("Kachel muss zwischen 0,01 und 10000 liegen");
        return;
    }
    if (!old_valid && data_prompt(g_md.win,
            L"Der bisherige Kachelwert ist ungültig. Soll nur dieser Wert ersetzt werden?",
            L"Material-Kachel", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    const MaterialInfo* current = mat_find(name);
    if (g.project_epoch != epoch || g_md.sel != name || !current || current->document_index != index) return;
    JsonValue candidate = g_material_document;
    if (!material_set_tile(candidate, index, number.number()) || !mat_commit(std::move(candidate))) {
        ma_status("Nicht gespeichert: " + g_material_error);
        ma_refresh_info();
        return;
    }
    ma_refresh_info();
    ma_status("Kachel gespeichert: " + name);
}

// Die Auswahl vor einer möglichen Rückfrage als Wert sichern.
void ma_set_object_material(std::string material) {
    if (!g.objects || g.sel_obj < 0 || static_cast<size_t>(g.sel_obj) >= g.objects->arr.size()) return;
    if (!resolve_object_edits()) return;
    const JsonValue& object = g.objects->arr[static_cast<size_t>(g.sel_obj)];
    const ObjectPropsForm before = object_props_read(object);
    ObjectPropsForm after = before;
    after.material = material;
    ObjectPropsEdit edit = object_props_prepare(object, before, after);
    if (!edit.ok) {
        data_prompt(g_md.win, utf8_to_wide(edit.error).c_str(), L"Objekt-Material", MB_OK | MB_ICONWARNING);
        return;
    }
    const JsonValue* old = object.find("tex");
    const bool protected_old = old && old->is_str() && !g.object_field_editable[3];
    if (edit.changed && (edit.replaces_invalid || protected_old) && data_prompt(
            g_md.win, L"Das vorhandene Material ist fehlerhaft oder nicht vollständig darstellbar. "
                      L"Trotzdem ersetzen?",
            L"Objekt-Material", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    if (edit.changed) {
        cancel_object_drag();
        push_undo("Objekt-Material geändert");
        g.objects->arr[static_cast<size_t>(g.sel_obj)] = std::move(edit.value);
        g.dirty = true;
        sync_object_list();
        sync_property_fields();
        update_title();
    }
    ma_status(edit.changed ? "Objekt-Material geändert (Strg+S speichert)"
                           : "Objekt-Material unverändert");
}

void ma_apply_to_object() {
    if (!g_md.sel.empty()) ma_set_object_material(g_md.sel);
}

void ma_clear_object() { ma_set_object_material(""); }

void ma_delete() {
    const MaterialInfo* selected = mat_find(g_md.sel);
    if (!selected || !selected->imported || !g_material_writable) return;
    const std::string name = selected->name;
    const std::size_t index = selected->document_index;
    const std::uint64_t epoch = g.project_epoch;
    if (data_prompt(g_md.win,
            L"Materialeintrag entfernen? Die RGBA-Datei bleibt zur Sicherheit erhalten. "
            L"Karten und Objekte können weiterhin auf den Namen verweisen.",
            L"Material entfernen", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    const MaterialInfo* current = mat_find(name);
    if (g.project_epoch != epoch || g_md.sel != name || !current || current->document_index != index) return;
    JsonValue candidate = g_material_document;
    if (!material_remove(candidate, index) || !mat_commit(std::move(candidate))) {
        ma_status("Nicht entfernt: " + g_material_error);
        ma_refresh_info();
        return;
    }
    if (g.renderer) {
        g.renderer->remove_project_texture(name);
        if (g.cur_map >= 0) regen_terrain();
    }
    g_md.sel.clear();
    ma_refresh_list();
    ma_status("Materialeintrag entfernt; RGBA-Datei erhalten: " + name);
}

HWND ma_control(const wchar_t* cls, const wchar_t* text, DWORD style,
                int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                             ui_px(x), ui_px(y), ui_px(w), ui_px(h), g_md.win,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui_dialog_font()), TRUE);
    return c;
}

LRESULT CALLBACK material_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    // Auch eine bereits an die Listbox zugestellte Auswahl darf das Ziel
    // einer Rückfrage nicht ändern; die angezeigte Auswahl zurücksetzen.
    const bool data_modal = g.data_prompt_active || (g.props_dlg && g.dlg_mode != 1);
    if (data_modal) {
        if (msg == WM_COMMAND) {
            if (LOWORD(wp) == IDMA_LIST && HIWORD(wp) == LBN_SELCHANGE) {
                const auto it = std::find(g_md.names.begin(), g_md.names.end(), g_md.sel);
                const LPARAM original = g_md.indices_safe && it != g_md.names.end()
                    ? static_cast<LPARAM>(it - g_md.names.begin()) : -1;
                listbox_select_data(g_md.list, original);
            }
            return 0;
        }
        if (msg == WM_CLOSE) return 0;
    }
    switch (msg) {
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            const int code = HIWORD(wp);
            if (id == IDMA_LIST && code == LBN_SELCHANGE) {
                if (!g_md.indices_safe) {
                    listbox_select_data(g_md.list, -1);
                    ma_status("Materialliste unvollständig; Auswahl gesperrt. Bitte F3 erneut öffnen.");
                    return 0;
                }
                const LRESULT row = SendMessageW(g_md.list, LB_GETCURSEL, 0, 0);
                const LRESULT idx = row == LB_ERR ? LB_ERR :
                    SendMessageW(g_md.list, LB_GETITEMDATA, static_cast<WPARAM>(row), 0);
                if (idx >= 0 && static_cast<std::size_t>(idx) < g_md.names.size()) {
                    g_md.sel = g_md.names[static_cast<std::size_t>(idx)];
                    ma_refresh_info();
                }
                return 0;
            }
            if (id == IDMA_IMPORT)  { open_import_texture(); return 0; }
            if (!g_md.indices_safe && (id == IDMA_DEL || id == IDMA_APPLY || id == IDMA_TILESET)) {
                ma_status("Materialliste unvollständig; Auswahl gesperrt. Bitte F3 erneut öffnen.");
                return 0;
            }
            if (id == IDMA_DEL)     { ma_delete(); return 0; }
            if (id == IDMA_APPLY)   { ma_apply_to_object(); return 0; }
            if (id == IDMA_CLEAR)   { ma_clear_object(); return 0; }
            if (id == IDMA_TILESET) { ma_apply_tile(); return 0; }
            if (id == IDMA_CLOSE)   { DestroyWindow(h); return 0; }
            return 0;
        }
        case WM_CLOSE:
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            if (g_md.win == h) {
                g_md.win = nullptr;
                g_md.list = nullptr;
                g_md.ed_tile = nullptr;
                g_md.lbl_info = nullptr;
                g_md.lbl_status = nullptr;
            }
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void open_import_texture() {
    const std::uint64_t project_epoch = g.project_epoch;
    wchar_t file[MAX_PATH] = L"";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g.main;
    ofn.lpstrFilter = L"Bilder (*.png;*.bmp)\0*.png;*.bmp\0Alle Dateien (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    ofn.lpstrTitle = L"Grafik importieren (PNG/BMP)";
    if (!GetOpenFileNameW(&ofn)) return;
    if (project_epoch != g.project_epoch) {
        data_prompt(g.main, L"Das Projekt wurde während der Dateiauswahl gewechselt. Import abgebrochen.",
                    L"Grafik-Import", MB_OK | MB_ICONWARNING);
        return;
    }

    std::string name;
    if (mat_import_file(wide_to_utf8(file), name)) {
        status_mode(L"Textur importiert");
        if (g_md.win) {
            g_md.sel = name;
            ma_refresh_list();
            ma_status("Importiert: " + name);
        }
        // Vorschau-Objekte neu zeichnen lassen (nächster Frame genügt).
    } else {
        data_prompt(g.main, utf8_to_wide("Import abgebrochen: " + g_material_error).c_str(),
                    L"Grafik-Import", MB_OK | MB_ICONWARNING);
    }
}

void open_material_dialog() {
    if (g_md.win) {
        SetForegroundWindow(g_md.win);
        return;
    }
    if (g.project_dir.empty()) return;

    WNDCLASSW wc{};
    wc.lpfnWndProc = material_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorMatDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    RECT mr;
    GetWindowRect(g.main, &mr);
    g_md.win = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RuneEditorMatDlg",
                               L"Materialbase", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                               mr.left + ui_px(220), mr.top + ui_px(110), ui_px(660), ui_px(580),
                               g.main, nullptr, GetModuleHandleW(nullptr), nullptr);

    ma_control(L"Static", L"MATERIALIEN", 0, 12, 8, 200, 20, 0);
    g_md.list = ma_control(L"ListBox", nullptr,
                           WS_VSCROLL | WS_BORDER | LBS_NOTIFY | LBS_HASSTRINGS,
                           12, 30, 280, 460, IDMA_LIST);
    ma_control(L"Button", L"Importieren (PNG/BMP)...", BS_PUSHBUTTON,
               12, 500, 190, 30, IDMA_IMPORT);
    ma_control(L"Button", L"Löschen", BS_PUSHBUTTON,
               208, 500, 84, 30, IDMA_DEL);

    g_md.lbl_info = ma_control(L"Static", L"", SS_LEFT,
                               308, 30, 320, 110, IDMA_INFO);
    ma_control(L"Static", L"Kachel (m)", 0, 308, 152, 70, 20, 0);
    g_md.ed_tile = ma_control(L"Edit", nullptr, WS_BORDER | ES_RIGHT,
                              380, 148, 90, 24, IDMA_TILE);
    SendMessageW(g_md.ed_tile, EM_SETLIMITTEXT, 1024, 0);
    ma_control(L"Button", L"Kachel setzen", BS_PUSHBUTTON,
               480, 146, 148, 28, IDMA_TILESET);

    ma_control(L"Button", L"Auf ausgewähltes Objekt anwenden", BS_PUSHBUTTON,
               308, 190, 320, 30, IDMA_APPLY);
    ma_control(L"Button", L"Objekt-Material entfernen", BS_PUSHBUTTON,
               308, 226, 320, 30, IDMA_CLEAR);
    ma_control(L"Static",
               L"Das Material überschreibt alle Teile des Objekts.\n"
               L"Im Eigenschaften-Panel steht es als Feld \"Material\".",
               SS_LEFT, 308, 266, 320, 60, 0);
    g_md.lbl_status = ma_control(L"Static", L"", SS_LEFT,
                                 308, 330, 320, 40, IDMA_STATUS);

    ma_control(L"Button", L"Schließen", BS_PUSHBUTTON,
               308, 500, 320, 30, IDMA_CLOSE);

    g_md.sel.clear();
    for (const MaterialInfo& m : g_materials) {
        if (m.imported) { g_md.sel = m.name; break; }
    }
    if (g_md.sel.empty() && !g.tex_names.empty()) g_md.sel = g.tex_names.front();
    ma_refresh_list();
    if (!g_material_error.empty()) ma_status(g_material_error);
    tooltip_attach(g_md.win);   // B9
    ShowWindow(g_md.win, SW_SHOW);
    SetForegroundWindow(g_md.win);
}

void close_material_dialog() {
    if (g_md.win) DestroyWindow(g_md.win);
}

bool material_editor_focused() {
    if (!g_md.win) return false;
    HWND fg = GetForegroundWindow();
    return fg == g_md.win || (fg && IsChild(g_md.win, fg));
}

// ============================================================================
//  Etappe 17g, 19k.1, 41: Datenbank-Dialog (F9) wie RPG Maker XP
//
//  Bearbeitet projekte/<name>/data/database.json. Das Spiel liest sie via
//  Database.database und baut daraus die Party (Party.setup) und die Kämpfe
//  (Battle.start); Gold/Inventar wandern mit den Spielständen.
//
//  Seit Etappe 41 hat der Dialog alle 13 XP-Register in XP-Reihenfolge als
//  echte Registerkarten (SysTabControl32, mehrzeilig bei wenig Platz):
//  Helden, Klassen, Fertigkeiten, Items, Waffen, Rüstungen, Gegner, Truppen,
//  Zustände, Animationen, Tilesets, Gem. Events, System.
//  Felder, Auswahlwerte und Vorgaben stehen portabel in database_catalog.h,
//  die Geometrie in database_layout.h. "System" ist wie in XP ein einzelner
//  Datensatz statt einer Liste. Register ohne Engine-Wirkung sagen das in
//  der Hinweiszeile; ihre Daten bleiben trotzdem vollständig erhalten.
//  tools/sync_test.rb prüft den Katalog gegen die echte database.json.
// ============================================================================
enum {
    IDDB_LIST     = 8001,   // Eintrags-Liste (alle Register außer System)
    IDDB_TABS     = 8002,   // Registerkarten (13 Bereiche)
    IDDB_GOLD     = 8012,   // Startgold (Wurzelfeld, unabhängig vom Register)
    IDDB_F1       = 8020,   // Formularfelder (IDDB_F1 + Zeile)
    IDDB_NEW      = 8050,
    IDDB_DEL      = 8051,
    IDDB_SAVE     = 8052,
    IDDB_RELOAD   = 8053,
    IDDB_CLOSE    = 8054,
    IDDB_STATUS   = 8055,
    IDDB_MAX      = 8056,   // B5: „Change Maximum" (Listenlänge setzen)
    IDDB_CTX_NEW  = 8057,   // B5: Kontextmenü der Eintrags-Liste (Neu)
    IDDB_CTX_DEL  = 8058,   // B5: Kontextmenü (Löschen)
    IDDB_CTX_COPY = 8059,   // B5: Kontextmenü (Kopieren/Duplizieren)
    IDDB_L1       = 8060,   // Labels (IDDB_L1 + Zeile)
    IDDB_INFO     = 8080,   // Registerkopf (Name, Anzahl, Engine-Stand)
    IDDB_HINT     = 8081,   // Hinweis zum Register
    IDDB_BIG      = 8082,   // großes JSON-Feld (Befehle gemeinsamer Events)
    IDDB_BIGLBL   = 8083,
};

constexpr int DB_MAX_ROWS = DATABASE_FORM_FIELDS;   // 16 Felder in zwei Spalten

struct DatabaseDlgState {
    HWND win = nullptr;
    HWND tabs = nullptr;
    HWND list = nullptr;
    HWND ed_gold = nullptr;
    HWND ed[DB_MAX_ROWS] = {};    // Formularfelder (Text/Zahl/IDs)
    HWND cb[DB_MAX_ROWS] = {};    // B5: Dropdown für Auswahlfelder (Choice)
    bool field_choice[DB_MAX_ROWS] = {};   // Zeile ist ein Auswahlfeld -> cb statt ed
    HWND lbl[DB_MAX_ROWS] = {};   // zugehörige Labels
    HWND big = nullptr;           // JSON-Mehrzeiler
    HWND lbl_big = nullptr;
    HWND lbl_info = nullptr;
    HWND lbl_hint = nullptr;
    HWND lbl_status = nullptr;
    JsonValue root;      // komplette database.json
    // B5: Zusatzregister Schalter/Variablen (999 Nummern, nur Namen).
    NumberedRegistry switches, variables;
    int  tab = 0;        // Registerindex (Reihenfolge wie XP, dann Schalter/Variablen)
    int  sel = -1;
    int  big_row = -1;   // Zeile des JSON-Felds im aktuellen Register
    bool dirty = false;
    bool syncing = false;
    DatabaseForm before;
    bool field_editable[DB_MAX_ROWS] = {};
    bool gold_editable = false;
    bool hint_active = false;
    bool disk_present = false;
    std::string disk_text;   // Originalbytes für Konfliktprüfung beim Speichern
    // B9: Undo/Redo im Dialog. Der Schnappschuss hält auch die Schalter- und
    // Variablen-Namen, die erst beim Speichern ins JSON wandern.
    UndoHistory undo;
    // B5: Scroll-/Resize-Ausschnitt wie beim F6-Fenster (event_view_win.h).
    rune::editor::EventViewState view;
};

static DatabaseDlgState g_db;

std::string db_path() {
    return g.project_dir + "\\database.json";
}

// Register -> Schlüssel in database.json (Liste oder beim System ein Objekt).
const char* db_tab_key(int tab) {
    if (database_numbered_tab(tab)) return database_numbered_key(tab);
    return database_area(tab).key;
}

bool db_is_object_area() {
    return database_area(g_db.tab).kind == DatabaseAreaKind::Object;
}

// B5: Schalter/Variablen haben eine feste Nummernliste (1..999) und pflegen nur
// Namen. Sie nutzen nicht den Eintrags-/ID-Pfad der zwölf XP-Listen.
bool db_is_numbered_area() { return database_numbered_tab(g_db.tab); }

NumberedRegistry& db_numbered() {
    return g_db.tab == DB_TAB_VARIABLES ? g_db.variables : g_db.switches;
}

// Das bloße Öffnen/Wechseln eines Registers darf fehlende oder fehlerhafte
// Sammlungen nicht durch leere Listen ersetzen.
JsonValue* db_array(const char* key) {
    JsonValue* a = g_db.root.find(key);
    return a && a->is_arr() ? a : nullptr;
}

JsonValue* db_entry() {
    // B5: Schalter/Variablen haben keinen JSON-Eintrag; sie pflegen nur Namen.
    if (db_is_numbered_area()) return nullptr;
    // System ist ein einzelnes Objekt; es gibt keine Auswahl und keine Liste.
    if (db_is_object_area()) return g_db.root.find(db_tab_key(g_db.tab));
    JsonValue* a = db_array(db_tab_key(g_db.tab));
    if (!a || g_db.sel < 0 || static_cast<size_t>(g_db.sel) >= a->arr.size()) return nullptr;
    return &a->arr[static_cast<size_t>(g_db.sel)];
}

std::vector<DatabaseFieldSpec> db_specs() {
    // B5: nummerierte Register haben genau ein Feld — den Namen der Nummer.
    if (db_is_numbered_area()) return { database_text("name", "Name") };
    return database_area_fields(g_db.tab);
}

// Zeile des großen JSON-Felds (-1, wenn das Register keines hat).
int db_big_row(const std::vector<DatabaseFieldSpec>& specs) {
    for (size_t i = 0; i < specs.size(); ++i)
        if (specs[i].kind == DatabaseFieldKind::Json) return static_cast<int>(i);
    return -1;
}

std::string db_text(HWND control) { return control_text(control); }

void db_status(const std::string& text) {
    if (g_db.lbl_status) ev_set_text(g_db.lbl_status, text);
}

bool db_load() {
    const auto fail = [](const wchar_t* message) {
        data_prompt(g_db.win, message, L"Datenbank nicht geladen", MB_OK | MB_ICONERROR);
        return false;
    };
    DocumentStore store;
    DocumentSnapshot snapshot;
    assets::Result result = store.open(g.root, g.project_name, false, "database.json");
    if (result == assets::Result::Ok) result = store.observe(snapshot);
    if (result != assets::Result::Ok) {
        document_result_notice(g_db.win, L"Datenbank nicht geladen", result, {}, g.project_dir);
        return false;
    }
    JsonValue loaded = JsonValue::make_obj();
    if (snapshot.present) {
        switch (database_parse_document(snapshot.bytes, loaded)) {
            case DatabaseParseStatus::InvalidJson:
                return fail(L"database.json enthält ungültiges JSON. Sie wird nicht überschrieben.");
            case DatabaseParseStatus::InvalidRoot:
                return fail(L"Die Datenbankwurzel ist kein Objekt. Sie wird nicht überschrieben.");
            case DatabaseParseStatus::InvalidUtf8:
                return fail(L"Die Datenbank enthält ungültiges UTF-8 oder Unicode. Sie wird nicht überschrieben.");
            case DatabaseParseStatus::DuplicateKey:
                return fail(L"Die Datenbank enthält doppelte Schlüssel. Sie wird nicht überschrieben.");
            case DatabaseParseStatus::Nonfinite:
                return fail(L"Die Datenbank enthält eine nicht darstellbare Kommazahl. Sie wird nicht überschrieben.");
            case DatabaseParseStatus::Ok: break;
        }
    }
    // Eine noch nicht vorhandene Datei entsteht erst durch explizites Speichern.
    g_db.root = std::move(loaded);
    // B5: Schalter/Variablen-Namen mitladen (fehlende Schlüssel => leer).
    g_db.switches = NumberedRegistry::from_json(g_db.root.find("switches"));
    g_db.variables = NumberedRegistry::from_json(g_db.root.find("variables"));
    g_db.disk_present = snapshot.present;
    g_db.disk_text = std::move(snapshot.bytes);
    g_db.dirty = false;
    undo_history_clear(g_db.undo);   // B9: neuer Stand, neuer Verlauf
    return true;
}

// Ein Steuerelement an seine 96-DPI-Position setzen (Layout ist portabel).
// B5: Die Position wird im Ausschnitt gemerkt; db_form_layout wendet sie am
// Ende gesammelt an (ein Rutsch statt vieler einzelner SetWindowPos-Aufrufe).
void db_place(HWND control, const DatabaseRect& rect) {
    if (!control) return;
    for (EventViewControl& eintrag : g_db.view.controls) {
        if (eintrag.window != control) continue;
        eintrag.x = rect.x;
        eintrag.y = rect.y;
        eintrag.width = rect.w;
        eintrag.height = rect.h;
        return;
    }
}

// Alle Kinder an ihre gemerkte Position bringen und die Scrollleisten stellen.
void db_layout_apply() {
    if (!g_db.win) return;
    event_view_update(g_db.view, g_db.win, true);
}

void db_show(HWND control, bool visible) {
    if (control) ShowWindow(control, visible ? SW_SHOW : SW_HIDE);
}

// B5: Auswahlfelder (Choice) nutzen ein editierbares Dropdown (CBS_DROPDOWN).
// Der Edit-Teil bleibt wie ein Edit-Feld lesbar/schreibbar, deshalb läuft der
// gesamte Textfluss (db_text/ev_set_text/field_editable) unverändert weiter.
HWND db_field_ctl(int i) {
    return g_db.field_choice[i] && g_db.cb[i] ? g_db.cb[i] : g_db.ed[i];
}

// Dropdown-Liste mit den erlaubten Werten füllen. Der aktuelle Text steht im
// Edit-Teil (auch ein unbekannter Altwert bleibt so erhalten); die Liste bietet
// nur gültige Werte zur Auswahl.
void db_combo_fill(HWND cb, const std::vector<std::string>& choices) {
    if (!cb) return;
    SendMessageW(cb, CB_RESETCONTENT, 0, 0);
    for (const std::string& c : choices) {
        const std::wstring w = utf8_to_wide(c);
        SendMessageW(cb, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(w.c_str()));
    }
}

// Formular je Register beschriften und platzieren. Das JSON-Feld bekommt
// die große Fläche unter den Spalten, alle anderen Felder zwei Spalten.
void db_form_layout() {
    const std::vector<DatabaseFieldSpec> specs = db_specs();
    g_db.big_row = db_big_row(specs);
    const bool object_area = db_is_object_area();
    const int small_count = static_cast<int>(specs.size()) - (g_db.big_row >= 0 ? 1 : 0);
    const DatabaseLayout layout = database_layout(small_count, g_db.big_row >= 0, !object_area);

    int slot = 0;
    for (int i = 0; i < DB_MAX_ROWS; ++i) {
        const bool used = static_cast<size_t>(i) < specs.size() && i != g_db.big_row;
        if (!used) {
            db_show(g_db.lbl[i], false);
            db_show(g_db.ed[i], false);
            db_show(g_db.cb[i], false);
            EnableWindow(g_db.ed[i], FALSE);
            EnableWindow(g_db.cb[i], FALSE);
            g_db.field_choice[i] = false;
            continue;
        }
        const DatabaseFieldSpec& spec = specs[static_cast<size_t>(i)];
        const bool choice = spec.kind == DatabaseFieldKind::Choice && !spec.choices.empty();
        g_db.field_choice[i] = choice;
        const DatabaseRect& label_rect = layout.label[slot];
        const DatabaseRect& field_rect = layout.field[slot];
        db_place(g_db.lbl[i], label_rect);
        // B5: Auswahlfelder als Dropdown. Die aufgeklappte Liste braucht mehr
        // Höhe; der Edit-Teil bleibt oben an der Feldposition.
        const DatabaseRect combo_rect{ field_rect.x, field_rect.y, field_rect.w, field_rect.h + 132 };
        db_place(g_db.ed[i], field_rect);
        db_place(g_db.cb[i], combo_rect);
        db_show(g_db.lbl[i], true);
        db_show(g_db.ed[i], !choice);
        db_show(g_db.cb[i], choice);
        if (choice) db_combo_fill(g_db.cb[i], spec.choices);
        // Die Werteliste steckt jetzt im Dropdown, nicht mehr in der Beschriftung.
        SetWindowTextW(g_db.lbl[i], utf8_to_wide(spec.label ? spec.label : spec.key).c_str());
        ++slot;
    }

    // Großes JSON-Feld: nur ein Register hat es (Befehle gemeinsamer Events).
    const bool big_used = g_db.big_row >= 0;
    db_show(g_db.lbl_big, big_used);
    db_show(g_db.big, big_used);
    if (big_used) {
        const DatabaseFieldSpec& spec = specs[static_cast<size_t>(g_db.big_row)];
        SetWindowTextW(g_db.lbl_big, utf8_to_wide(spec.label ? spec.label : spec.key).c_str());
        db_place(g_db.lbl_big, layout.big_label);
        db_place(g_db.big, layout.big);
    }

    db_place(g_db.lbl_hint, layout.hint);
    const bool numbered = db_is_numbered_area();
    std::wstring hint;
    if (numbered) {
        // B5: Schalter/Variablen — feste Nummernliste, der Name ist die Adresse.
        hint = utf8_to_wide(database_numbered_hint(g_db.tab));
        hint += L"\r\nEngine: Das Spiel liest diese Namen.";
        hint += L"\r\nFeste Nummern 1..999: kein Neu/Löschen/Kopieren. Leerer Name = unbenannt.";
    } else {
        const DatabaseArea& area = database_area(g_db.tab);
        hint = utf8_to_wide(area.hint);
        hint += L"\r\n";
        hint += area.engine == DatabaseEngineState::Wired
            ? L"Engine: Das Spiel liest diese Daten."
            : L"Engine: noch ohne Wirkung - Daten werden vorbereitet und vollständig gespeichert.";
        if (object_area)
            hint += L"\r\nSystem ist ein einzelner Datensatz: keine Liste, kein Neu/Löschen.";
    }
    SetWindowTextW(g_db.lbl_hint, hint.c_str());

    // System hat keine Liste; die Knöpfe bleiben sichtbar, aber gesperrt.
    // B5: nummerierte Register haben eine feste Größe — Neu/Löschen/Anzahl gesperrt.
    const BOOL list_ok = object_area ? FALSE : TRUE;
    const BOOL size_ok = (object_area || numbered) ? FALSE : TRUE;
    db_show(g_db.list, !object_area);
    EnableWindow(g_db.list, list_ok);
    EnableWindow(GetDlgItem(g_db.win, IDDB_NEW), size_ok);
    EnableWindow(GetDlgItem(g_db.win, IDDB_DEL), size_ok);
    EnableWindow(GetDlgItem(g_db.win, IDDB_MAX), size_ok);
    db_layout_apply();   // B5: neue Positionen setzen und Scrollleisten stellen
}

// Kopfzeile: Registername, Anzahl Einträge, Speicherstand.
void db_refresh_info() {
    if (!g_db.lbl_info) return;
    // B5: Schalter/Variablen — feste 999 Nummern, davon N benannt.
    if (db_is_numbered_area()) {
        std::wstring text = utf8_to_wide(database_numbered_label(g_db.tab));
        text += L" - " + std::to_wstring(EC_NUMBERED_MAX) + L" Nummern, " +
                std::to_wstring(database_numbered_named_count(db_numbered())) + L" benannt";
        SetWindowTextW(g_db.lbl_info, text.c_str());
        return;
    }
    const DatabaseArea& area = database_area(g_db.tab);
    std::wstring text = utf8_to_wide(area.label);
    if (db_is_object_area()) {
        const JsonValue* entry = g_db.root.find(area.key);
        text += entry && entry->is_obj() ? L" - ein Datensatz"
              : entry ? L" - ungültiger Datensatz" : L" - noch nicht angelegt";
    } else {
        const JsonValue* array = db_array(area.key);
        text += L" - " + std::to_wstring(array ? array->arr.size() : 0) + L" Einträge";
        if (!array && g_db.root.find(area.key)) text += L" (keine Liste!)";
    }
    SetWindowTextW(g_db.lbl_info, text.c_str());
}

void db_refresh_lists() {
    if (!g_db.win) return;
    SendMessageW(g_db.list, LB_RESETCONTENT, 0, 0);
    // B5: Schalter/Variablen — alle 999 Nummern, Auswahl ist die Nummer-1.
    if (db_is_numbered_area()) {
        const NumberedRegistry& reg = db_numbered();
        if (g_db.sel < 0 || g_db.sel >= EC_NUMBERED_MAX) g_db.sel = 0;
        for (int n = 1; n <= EC_NUMBERED_MAX; ++n) {
            const std::wstring label = utf8_to_wide(reg.label(n));
            const int idx = static_cast<int>(SendMessageW(
                g_db.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str())));
            if (idx >= 0) SendMessageW(g_db.list, LB_SETITEMDATA, idx, static_cast<LPARAM>(n - 1));
        }
        SendMessageW(g_db.list, LB_SETCURSEL, static_cast<WPARAM>(g_db.sel), 0);
        return;
    }
    if (db_is_object_area()) { g_db.sel = -1; return; }
    const JsonValue* arr = db_array(db_tab_key(g_db.tab));
    if (!arr) { g_db.sel = -1; return; }
    int selected_row = -1;
    for (int i = 0; i < static_cast<int>(arr->arr.size()); ++i) {
        const std::wstring label = utf8_to_wide(
            database_list_label(g_db.tab, i, arr->arr[static_cast<size_t>(i)]));
        const int idx = static_cast<int>(SendMessageW(
            g_db.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str())));
        if (idx >= 0) {
            SendMessageW(g_db.list, LB_SETITEMDATA, idx, static_cast<LPARAM>(static_cast<INT_PTR>(i)));
            if (i == g_db.sel) selected_row = idx;
        }
    }

    if (selected_row >= 0) SendMessageW(g_db.list, LB_SETCURSEL, selected_row, 0);
    else g_db.sel = -1;
}

// Ein Mehrzeiler zeigt CRLF; zurück gelesen wird wieder LF. Nur wenn die
// Anzeige den Wert verlustfrei wiedergibt, darf das Feld bearbeitet werden.
void db_set_big_text(const std::string& text) {
    SetWindowTextW(g_db.big, utf8_to_wide(event_multiline_view(text)).c_str());
}

std::string db_big_text() {
    return database_lines_lf(control_text(g_db.big));
}

void db_refresh_fields() {
    if (!g_db.win) return;
    const bool was_syncing = g_db.syncing;
    g_db.syncing = true;
    const std::vector<DatabaseFieldSpec> specs = db_specs();
    const JsonValue* entry = db_entry();
    // Beim System darf ein fehlendes oder kaputtes Objekt neu gefüllt werden;
    // database_system_prepare fragt vorher, ob Altdaten ersetzt werden.
    // B5: Schalter/Variablen haben keinen JSON-Eintrag — ihr Name kommt aus dem
    // Nummernregister und ist immer bearbeitbar.
    const bool numbered = db_is_numbered_area();
    const bool valid = numbered || db_is_object_area() || (entry && entry->is_obj());
    g_db.before = database_form_read(g_db.root, entry, specs);
    if (numbered && !g_db.before.fields.empty())
        g_db.before.fields[0] = db_numbered().name_of(g_db.sel + 1);
    bool protected_field = false;
    for (int i = 0; i < DB_MAX_ROWS; ++i) {
        const bool used = static_cast<size_t>(i) < specs.size();
        const std::string text = used ? g_db.before.fields[static_cast<size_t>(i)] : std::string();
        if (used && i == g_db.big_row) {
            db_set_big_text(text);
            const JsonValue* value = entry && entry->is_obj() ? entry->find(specs[static_cast<size_t>(i)].key) : nullptr;
            g_db.field_editable[i] = database_json_representable(value) && db_big_text() == text;
            if (!g_db.field_editable[i]) protected_field = true;
            EnableWindow(g_db.big, g_db.field_editable[i] ? TRUE : FALSE);
            continue;
        }
        HWND field = db_field_ctl(i);   // B5: Dropdown für Choice, sonst Edit
        ev_set_text(field, text);
        g_db.field_editable[i] = valid && used && database_single_line(text) && db_text(field) == text;
        if (valid && used && !g_db.field_editable[i]) protected_field = true;
        EnableWindow(field, g_db.field_editable[i] ? TRUE : FALSE);
    }
    EnableWindow(GetDlgItem(g_db.win, IDDB_DEL),
                 !db_is_object_area() && entry ? TRUE : FALSE);
    ev_set_text(g_db.ed_gold, g_db.before.gold);
    g_db.gold_editable = database_single_line(g_db.before.gold) && db_text(g_db.ed_gold) == g_db.before.gold;
    EnableWindow(g_db.ed_gold, g_db.gold_editable ? TRUE : FALSE);
    if (!g_db.gold_editable) protected_field = true;
    g_db.hint_active = protected_field || (entry && !valid);
    if (protected_field)
        db_status("Nicht darstellbares Feld gesperrt; seine Daten bleiben erhalten.");
    else if (entry && !valid)
        db_status("Ungültiger Eintrag: unverändert lassen oder ausdrücklich löschen.");
    else if (g_db.dirty)
        db_status("Geändert - noch nicht gespeichert");
    else
        db_status("database.json: " + db_path());
    g_db.syncing = was_syncing;
}

void db_refresh() {
    const bool was_syncing = g_db.syncing;
    g_db.syncing = true;
    db_form_layout();
    db_refresh_lists();
    db_refresh_info();
    db_refresh_fields();
    g_db.syncing = was_syncing;
}

DatabaseForm db_current_form() {
    DatabaseForm current = g_db.before;
    if (g_db.gold_editable) current.gold = db_text(g_db.ed_gold);
    for (size_t i = 0; i < current.fields.size(); ++i) {
        if (!g_db.field_editable[i]) continue;
        current.fields[i] = static_cast<int>(i) == g_db.big_row ? db_big_text() : db_text(db_field_ctl(static_cast<int>(i)));
    }
    return current;
}

bool db_pending() {
    const DatabaseForm current = db_current_form();
    return current.gold != g_db.before.gold || current.fields != g_db.before.fields;
}

// Validiert Gold und Eintrag gemeinsam auf Kopien; erst nach Bestätigung
// werden nur die geänderten Felder übernommen. Beim Löschen eines Eintrags
// kann das Eintragsformular übersprungen werden, Gold bleibt aber erhalten.
// ---- B9: Undo/Redo in der Datenbank (Strg+Z / Strg+Y) -------------------
// Schnappschuss = database.json plus die beiden Nummernregister. Das JSON
// bleibt dabei unverändert (document_snapshot.h mischt nichts hinein).
std::string db_snapshot() {
    std::vector<DocumentPart> parts;
    parts.push_back({"switches", g_db.switches.to_json()});
    parts.push_back({"variables", g_db.variables.to_json()});
    return document_snapshot_write(g_db.root, parts);
}

void db_push_undo(const std::string& label, const std::string& before) {
    undo_history_push(g_db.undo, label, before);
}

void db_restore_snapshot(const std::string& text) {
    JsonValue root;
    std::vector<JsonValue> parts;
    if (!document_snapshot_read(text, root, {"switches", "variables"}, parts)) {
        db_status("Rückgängig fehlgeschlagen - Schnappschuss unbrauchbar");
        return;
    }
    g_db.root = std::move(root);
    g_db.switches = NumberedRegistry::from_json(&parts[0]);
    g_db.variables = NumberedRegistry::from_json(&parts[1]);
    // Die Auswahl kann verschwunden sein (gelöschter Eintrag kommt zurück,
    // angelegter verschwindet) - auf einen gültigen Platz klemmen.
    if (db_is_numbered_area()) {
        if (g_db.sel < 0 || g_db.sel >= EC_NUMBERED_MAX) g_db.sel = 0;
    } else if (db_is_object_area()) {
        g_db.sel = -1;
    } else {
        const JsonValue* arr = db_array(db_tab_key(g_db.tab));
        const int anzahl = arr && arr->is_arr() ? static_cast<int>(arr->arr.size()) : 0;
        if (g_db.sel >= anzahl) g_db.sel = anzahl - 1;
        if (g_db.sel < 0 && anzahl > 0) g_db.sel = 0;
    }
    g_db.dirty = true;
    db_refresh();
    g_db.before = db_current_form();
}

void db_undo_action() {
    if (g_db.undo.undo.empty()) { db_status("Nichts rückgängig"); return; }
    std::string text, label;
    if (!undo_history_undo(g_db.undo, db_snapshot(), text, label)) return;
    db_restore_snapshot(text);
    db_status("Rückgängig: " + label);
}

void db_redo_action() {
    if (g_db.undo.redo.empty()) { db_status("Nichts wiederholen"); return; }
    std::string text, label;
    if (!undo_history_redo(g_db.undo, db_snapshot(), text, label)) return;
    db_restore_snapshot(text);
    db_status("Wiederholt: " + label);
}

bool db_apply(bool include_entry = true) {
    // B9: Stand vor der Änderung merken; abgelegt wird erst nach Erfolg.
    const std::string undo_before = db_snapshot();
    // B5: Schalter/Variablen pflegen nur den Namen einer Nummer. Gold bleibt ein
    // unabhängiges Wurzelfeld und wird wie sonst geprüft und übernommen.
    if (db_is_numbered_area()) {
        bool renamed = false;
        DatabaseForm gold_before, gold_after;
        gold_before.gold = g_db.before.gold;
        gold_after.gold = g_db.gold_editable ? db_text(g_db.ed_gold) : g_db.before.gold;
        // Leere Feldliste => es wird ausschließlich Gold geprüft/geschrieben.
        const DatabaseEdit gedit = database_form_prepare(g_db.root, nullptr, {}, gold_before, gold_after);
        if (!gedit.ok) {
            data_prompt(g_db.win, utf8_to_wide(gedit.error).c_str(), L"Ungültige Eingabe", MB_OK | MB_ICONWARNING);
            SetFocus(g_db.ed_gold);
            return false;
        }
        if (gedit.replaces_invalid && data_prompt(
                g_db.win,
                L"Diese Änderung ersetzt fehlerhafte oder nicht eindeutig darstellbare Altdaten. Fortfahren?",
                L"Datenbank", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return false;
        if (include_entry && !g_db.before.fields.empty() && g_db.field_editable[0]) {
            const NumberedRenameResult r = database_numbered_rename(
                db_numbered(), g_db.sel + 1, db_text(db_field_ctl(0)));
            if (!r.ok) {
                data_prompt(g_db.win, utf8_to_wide(r.error).c_str(), L"Ungültiger Name", MB_OK | MB_ICONWARNING);
                SetFocus(db_field_ctl(0));
                return false;
            }
            if (r.changed) g_db.dirty = true;
            renamed = r.changed;
        }
        // Nur Gold wird geschrieben; entry_changed ist bei leerer Feldliste nie gesetzt.
        if (!database_system_commit(g_db.root, db_tab_key(g_db.tab), gedit)) return false;
        if (gedit.changed) g_db.dirty = true;
        if (gedit.changed || renamed) db_push_undo("Schalter/Variablen bzw. Startgold", undo_before);
        if (g_db.dirty) db_status("Geändert - noch nicht gespeichert");
        g_db.before = db_current_form();
        return true;
    }
    const std::vector<DatabaseFieldSpec> specs = db_specs();
    const bool object_area = db_is_object_area();
    DatabaseForm after = db_current_form();
    if (!include_entry) after.fields = g_db.before.fields;
    const DatabaseEdit edit = object_area
        ? database_system_prepare(g_db.root, db_entry(), specs, g_db.before, after)
        : database_form_prepare(g_db.root, db_entry(), specs, g_db.before, after);
    if (!edit.ok) {
        const std::string message = (edit.field.empty() ? std::string() : edit.field + ": ") + edit.error;
        data_prompt(g_db.win, utf8_to_wide(message).c_str(), L"Ungültige Eingabe", MB_OK | MB_ICONWARNING);
        if (edit.gold_error) SetFocus(g_db.ed_gold);
        else {
            for (size_t i = 0; i < specs.size(); ++i) {
                if (edit.field != specs[i].key) continue;
                SetFocus(static_cast<int>(i) == g_db.big_row ? g_db.big : db_field_ctl(static_cast<int>(i)));
                break;
            }
        }
        return false;
    }
    if (edit.replaces_invalid && data_prompt(
            g_db.win,
            L"Diese Änderung ersetzt fehlerhafte oder nicht eindeutig darstellbare Altdaten. Fortfahren?",
            L"Datenbank", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return false;
    const bool committed = object_area
        ? database_system_commit(g_db.root, db_tab_key(g_db.tab), edit)
        : database_form_commit(g_db.root, db_tab_key(g_db.tab), g_db.sel, edit);
    if (!committed) {
        data_prompt(g_db.win, L"Der Eintrag ist nicht mehr verfügbar. Es wurde nichts übernommen.",
                    L"Datenbank", MB_OK | MB_ICONERROR);
        return false;
    }
    if (edit.changed) {
        g_db.dirty = true;
        db_push_undo(std::string("Datenbank: ") + database_area(g_db.tab).label, undo_before);
        db_status("Geändert - noch nicht gespeichert");
    }
    g_db.before = std::move(after);
    return true;
}

void db_add() {
    if (db_is_object_area() || db_is_numbered_area()) return;   // System / feste Nummernliste
    if (!db_apply()) return;
    const std::string undo_before = db_snapshot();   // B9
    const char* key = db_tab_key(g_db.tab);
    JsonValue* arr = db_array(key);
    if (!arr) {
        if (g_db.root.find(key) && data_prompt(
                g_db.win, L"Die Sammlung ist keine Liste. Durch Neu wird sie ersetzt. Fortfahren?",
                L"Datenbank", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
        arr = &g_db.root.set(key, JsonValue::make_arr());
    }
    // Vorgaben und freie ID kommen aus dem portablen Katalog (Etappe 41).
    JsonValue e = database_default_entry(g_db.tab, arr);
    arr->arr.push_back(std::move(e));
    g_db.sel = static_cast<int>(arr->arr.size()) - 1;
    g_db.dirty = true;
    db_push_undo(std::string("Eintrag angelegt: ") + database_area(g_db.tab).label, undo_before);
    db_refresh();
    if (!g_db.hint_active) db_status("Neuen Eintrag angelegt - Speichern nicht vergessen");
}

void db_delete() {
    if (db_is_object_area() || db_is_numbered_area()) return;   // System / feste Nummernliste
    JsonValue* arr = db_array(db_tab_key(g_db.tab));
    if (!arr || g_db.sel < 0 || static_cast<size_t>(g_db.sel) >= arr->arr.size()) return;
    if (data_prompt(g_db.win, L"Diesen Eintrag und seine Zusatzdaten wirklich löschen?",
                    L"Datenbank", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    if (!db_apply(false)) return;
    const std::string undo_before = db_snapshot();   // B9
    // Gold kann beim Setzen die Wurzel-Paarliste und damit arr verschieben.
    arr = db_array(db_tab_key(g_db.tab));
    arr->arr.erase(arr->arr.begin() + g_db.sel);
    if (g_db.sel >= static_cast<int>(arr->arr.size())) {
        g_db.sel = static_cast<int>(arr->arr.size()) - 1;
    }
    g_db.dirty = true;
    db_push_undo(std::string("Eintrag gelöscht: ") + database_area(g_db.tab).label, undo_before);
    db_refresh();
    if (!g_db.hint_active) db_status("Eintrag gelöscht - Speichern nicht vergessen");
}

// B5: Kopieren — dupliziert den gewählten Eintrag mit neuer freier ID (XP-artig).
void db_copy() {
    if (db_is_object_area() || db_is_numbered_area()) return;   // System / feste Nummernliste
    if (!db_apply()) return;
    const std::string undo_before = db_snapshot();   // B9
    JsonValue* arr = db_array(db_tab_key(g_db.tab));
    JsonValue copy;
    if (!database_duplicate_entry(g_db.tab, arr, g_db.sel, copy)) return;
    arr->arr.push_back(std::move(copy));
    g_db.sel = static_cast<int>(arr->arr.size()) - 1;
    g_db.dirty = true;
    db_push_undo(std::string("Eintrag kopiert: ") + database_area(g_db.tab).label, undo_before);
    db_refresh();
    if (!g_db.hint_active) db_status("Eintrag kopiert - Speichern nicht vergessen");
}

// B5: Doppelklick auf einen Eintrag stellt den Fokus ins erste bearbeitbare Feld.
void db_focus_first_field() {
    for (int i = 0; i < DB_MAX_ROWS; ++i) {
        HWND c = db_field_ctl(i);
        if (c && IsWindowVisible(c) && IsWindowEnabled(c)) { SetFocus(c); return; }
    }
    if (g_db.big && IsWindowVisible(g_db.big) && IsWindowEnabled(g_db.big)) SetFocus(g_db.big);
}

// B5: „Change Maximum" — setzt die Liste auf eine feste Anzahl (XP-Verhalten).
// Wachsen legt Vorgaben-Einträge an, Schrumpfen entfernt die letzten (mit Rückfrage).
void db_change_maximum() {
    if (db_is_object_area() || db_is_numbered_area()) return;
    if (!db_apply()) return;
    const std::string undo_before = db_snapshot();   // B9
    const char* key = db_tab_key(g_db.tab);
    JsonValue* arr = db_array(key);
    if (!arr) {
        if (g_db.root.find(key) && data_prompt(
                g_db.win, L"Die Sammlung ist keine Liste. Sie wird durch eine neue Liste ersetzt. Fortfahren?",
                L"Datenbank", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
        arr = &g_db.root.set(key, JsonValue::make_arr());
    }
    const int current = static_cast<int>(arr->arr.size());
    int target = current;
    if (!editor_prompt_int(g_db.win, L"Change Maximum", L"Anzahl Einträge (0–9999):", current, target)) return;
    if (target < 0) target = 0;
    if (target > DB_LIST_MAX) target = DB_LIST_MAX;
    if (target < current && data_prompt(g_db.win,
            L"Die letzten Einträge und ihre Zusatzdaten werden entfernt. Fortfahren?",
            L"Datenbank", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    // Gold aus db_apply kann die Wurzel-Paarliste verschieben -> arr neu holen.
    arr = db_array(key);
    if (!arr) arr = &g_db.root.set(key, JsonValue::make_arr());
    const DatabaseResizePlan plan = database_resize_list(g_db.tab, *arr, target);
    if (g_db.sel >= static_cast<int>(arr->arr.size()))
        g_db.sel = static_cast<int>(arr->arr.size()) - 1;
    g_db.dirty = true;
    if (plan.added > 0 || plan.removed > 0)
        db_push_undo(std::string("Anzahl geändert: ") + database_area(g_db.tab).label, undo_before);
    db_refresh();
    if (!g_db.hint_active)
        db_status("Anzahl gesetzt: " + std::to_string(plan.new_count) + " (" +
                  std::to_string(plan.added) + " neu, " + std::to_string(plan.removed) +
                  " entfernt) - Speichern nicht vergessen");
}

bool db_save() {
    if (!db_apply()) return false;
    // B5: Schalter/Variablen-Namen zurückschreiben. Ein unbenanntes Register
    // erzeugt keinen neuen Schlüssel; nicht darstellbare Altdaten bleiben stehen.
    const auto write_numbered = [](const char* key, const NumberedRegistry& reg) {
        const JsonValue* old = g_db.root.find(key);
        if (old && !old->is_obj() && !old->is_arr()) return;
        if (!old && database_numbered_named_count(reg) == 0) return;
        g_db.root.set(key, reg.to_json());
    };
    write_numbered("switches", g_db.switches);
    write_numbered("variables", g_db.variables);
    if (!database_document_utf8(g_db.root) || !database_document_serializable(g_db.root) ||
        database_document_duplicates(g_db.root)) {
        data_prompt(g_db.win, L"Die Datenbank enthält ungültiges Unicode, doppelte Schlüssel "
                              L"oder eine nicht darstellbare Zahl. Sie wird nicht überschrieben.",
                    L"Datenbank nicht gespeichert", MB_OK | MB_ICONERROR);
        return false;
    }
    std::string output = json_write(g_db.root);
    DocumentStore store;
    DocumentRecovery recovery;
    assets::Result result = store.open(g.root, g.project_name, false, "database.json");
    if (result == assets::Result::Ok) {
        const DocumentOutcome outcome = document_save_confirmed(
            store, g_db.disk_present, g_db.disk_text, output, [] {
                return data_prompt(g_db.win,
                    L"database.json wurde außerhalb dieses Dialogs geändert, angelegt oder entfernt. "
                    L"Trotzdem mit dem Dialogstand überschreiben?",
                    L"Datenbank-Konflikt", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES;
            }, recovery);
        if (outcome.cancelled) return false;
        result = outcome.result;
    }
    if (result != assets::Result::Ok) {
        db_status("FEHLER: database.json konnte nicht sicher geschrieben werden");
        document_result_notice(g_db.win, L"Datenbank nicht gespeichert", result, recovery, g.project_dir);
        return false;
    }
    g_db.disk_present = true;
    g_db.disk_text = std::move(output);
    g_db.dirty = false;
    db_refresh();
    if (!g_db.hint_active) db_status("Gespeichert: database.json");
    document_result_notice(g_db.win, L"Datenbank gespeichert", result, recovery, g.project_dir);
    return true;
}

bool database_request_close() {
    if (!g_db.win) return true;
    if (g_db.dirty || db_pending()) {
        const int result = data_prompt(g_db.win, L"Änderungen an der Datenbank speichern?",
                                       L"Datenbank", MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON3);
        if ((result != IDYES && result != IDNO) || (result == IDYES && !db_save())) return false;
    }
    DestroyWindow(g_db.win);
    return true;
}

HWND db_control(const wchar_t* cls, const wchar_t* text, DWORD style,
                int x, int y, int w, int h, int id) {
    // B5: event_view_add legt das Kind an UND merkt seine 96-DPI-Position,
    // damit Scrollen, Rand-Resize und DPI-Wechsel alle Kinder mitnehmen.
    return event_view_add(g_db.view, g_db.win, cls, text, style, x, y, w, h, id);
}

LRESULT CALLBACK database_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (g.data_prompt_active || (g.props_dlg && g.dlg_mode != 1)) {
        if (msg == WM_CLOSE) return 0;
        // Eine Registerwahl, die schon vor der Sperre ankam, zurücksetzen.
        if (msg == WM_NOTIFY && g_db.tabs) {
            const NMHDR* nm = reinterpret_cast<const NMHDR*>(lp);
            if (nm && nm->idFrom == IDDB_TABS && nm->code == TCN_SELCHANGE)
                TabCtrl_SetCurSel(g_db.tabs, g_db.tab);
            return 0;
        }
        if (msg == WM_COMMAND) {
            const int id = LOWORD(wp), code = HIWORD(wp);
            // Falls eine Listenauswahl schon vor der Sperre im nativen
            // Control ankam, auf den noch gültigen Modellzustand zurücksetzen.
            if (id == IDDB_LIST && code == LBN_SELCHANGE && g_db.list)
                listbox_select_data(g_db.list, static_cast<LPARAM>(g_db.sel));
            return 0;
        }
    }
    // B5: Scrollleisten, Mausrad (Shift = waagerecht), Rand-Resize, DPI-Wechsel
    // und Mindestgröße macht dasselbe Framework wie beim F6-Fenster.
    if (event_view_message(g_db.view, h, msg, wp, lp)) return 0;
    switch (msg) {
        case WM_NOTIFY: {
            const NMHDR* nm = reinterpret_cast<const NMHDR*>(lp);
            if (nm && nm->idFrom == IDDB_TABS && nm->code == TCN_SELCHANGE && g_db.tabs) {
                if (g_db.syncing) return 0;
                const int wanted = TabCtrl_GetCurSel(g_db.tabs);
                if (wanted < 0 || wanted >= DB_TAB_COUNT || wanted == g_db.tab) return 0;
                // Erst das offene Formular übernehmen; scheitert es, bleibt
                // das alte Register sichtbar und die Eingaben stehen weiter da.
                if (!db_apply()) {
                    g_db.syncing = true;
                    TabCtrl_SetCurSel(g_db.tabs, g_db.tab);
                    g_db.syncing = false;
                    return 0;
                }
                g_db.tab = wanted;
                if (db_is_numbered_area()) {
                    g_db.sel = 0;   // B5: die 999 Nummern sind immer vorhanden
                } else {
                    const JsonValue* array = db_is_object_area() ? nullptr : db_array(db_tab_key(wanted));
                    g_db.sel = array && !array->arr.empty() ? 0 : -1;
                }
                db_refresh();
                return 0;
            }
            break;
        }
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            const int code = HIWORD(wp);
            if (g_db.syncing) return 0;

            if (code == LBN_SELCHANGE && id == IDDB_LIST) {
                const LRESULT row = SendMessageW(g_db.list, LB_GETCURSEL, 0, 0);
                const LRESULT item = row == LB_ERR ? LB_ERR : SendMessageW(g_db.list, LB_GETITEMDATA, row, 0);
                if (!db_apply()) {
                    g_db.syncing = true;
                    db_refresh_lists();   // alte Auswahl wiederherstellen; Eingaben behalten
                    g_db.syncing = false;
                    return 0;
                }
                g_db.sel = item == LB_ERR ? -1 : static_cast<int>(item);
                db_refresh();
                return 0;
            }
            // B5: Doppelklick auf einen Eintrag -> Fokus ins erste Formularfeld.
            if (code == LBN_DBLCLK && id == IDDB_LIST) {
                db_focus_first_field();
                return 0;
            }
            if ((code == EN_CHANGE || code == CBN_SELCHANGE || code == CBN_EDITCHANGE) &&
                (id == IDDB_GOLD || id == IDDB_BIG ||
                 (id >= IDDB_F1 && id < IDDB_F1 + DB_MAX_ROWS))) {
                if (!g_db.syncing) db_status("Eingabe geändert - noch nicht gespeichert");
                return 0;
            }
            if (code != BN_CLICKED) return 0;
            if (id == IDDB_NEW)    { db_add(); return 0; }
            if (id == IDDB_DEL)    { db_delete(); return 0; }
            if (id == IDDB_CTX_NEW)  { db_add(); return 0; }
            if (id == IDDB_CTX_DEL)  { db_delete(); return 0; }
            if (id == IDDB_CTX_COPY) { db_copy(); return 0; }
            if (id == IDDB_MAX)    { db_change_maximum(); return 0; }
            if (id == IDDB_SAVE)   { db_save(); return 0; }
            if (id == IDDB_RELOAD) {
                if ((g_db.dirty || db_pending()) && data_prompt(
                        h, L"Ungespeicherte Datenbankänderungen verwerfen und neu laden?",
                        L"Datenbank", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return 0;
                if (db_load()) {
                    g_db.sel = -1;
                    db_refresh();
                    if (!g_db.hint_active) db_status("Vom Datenträger neu geladen");
                }
                return 0;
            }
            if (id == IDDB_CLOSE)  { database_request_close(); return 0; }
            return 0;
        }
        case WM_CONTEXTMENU: {
            // B5: Rechtsklick auf die Eintrags-Liste => Neu/Kopieren/Löschen.
            if (g.data_prompt_active || (g.props_dlg && g.dlg_mode != 1)) return 0;
            if (reinterpret_cast<HWND>(wp) == g_db.list && g_db.list &&
                !db_is_object_area() && !db_is_numbered_area()) {
                POINT pt{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
                POINT cp = pt; ScreenToClient(g_db.list, &cp);
                const LRESULT hit = SendMessageW(g_db.list, LB_ITEMFROMPOINT, 0, MAKELPARAM(cp.x, cp.y));
                if (HIWORD(hit) == 0) {
                    const LRESULT item = SendMessageW(g_db.list, LB_GETITEMDATA, static_cast<WPARAM>(LOWORD(hit)), 0);
                    // Erst das offene Formular übernehmen, dann den getroffenen
                    // Eintrag wählen — Kopieren/Löschen wirken auf die Auswahl.
                    if (db_apply()) {
                        g_db.sel = item == LB_ERR ? -1 : static_cast<int>(item);
                        db_refresh();
                    }
                }
                const bool has_sel = g_db.sel >= 0;
                HMENU menu = CreatePopupMenu();
                AppendMenuW(menu, MF_STRING, IDDB_CTX_NEW, L"Neu");
                AppendMenuW(menu, MF_STRING | (has_sel ? 0 : MF_GRAYED), IDDB_CTX_COPY, L"Kopieren");
                AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(menu, MF_STRING | (has_sel ? 0 : MF_GRAYED), IDDB_CTX_DEL, L"Löschen");
                TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, h, nullptr);
                DestroyMenu(menu);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            database_request_close();
            return 0;
        case WM_DESTROY:
            if (g_db.win == h) {
                g_db.win = nullptr;
                g_db.tabs = nullptr;
                g_db.list = nullptr;
                g_db.ed_gold = nullptr;
                g_db.big = nullptr;
                g_db.lbl_big = nullptr;
                g_db.lbl_info = nullptr;
                g_db.lbl_hint = nullptr;
                for (int i = 0; i < DB_MAX_ROWS; ++i) {
                    g_db.ed[i] = nullptr;
                    g_db.cb[i] = nullptr;
                    g_db.field_choice[i] = false;
                    g_db.lbl[i] = nullptr;
                }
                g_db.lbl_status = nullptr;
                g_db.sel = -1;
                g_db.big_row = -1;
                g_db.before = DatabaseForm{};
                g_db.gold_editable = false;
                for (bool& editable : g_db.field_editable) editable = false;
                g_db.dirty = false;
                g_db.syncing = false;
                g_db.hint_active = false;
                g_db.disk_present = false;
                g_db.disk_text.clear();
                g_db.view.ready = false;
                g_db.view.controls.clear();
            }
            return 0;
        case WM_NCDESTROY:
            // Erst jetzt nutzt kein Kind die eigene Schrift mehr (wie F6).
            event_view_dispose(g_db.view);
            break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void open_database_dialog() {
    if (g_db.win) {
        SetForegroundWindow(g_db.win);
        return;
    }
    if (g.project_dir.empty()) return;

    WNDCLASSW wc{};
    wc.lpfnWndProc = database_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorDbDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    // Größe auf die Arbeitsfläche des aktuellen Monitors begrenzen und am
    // Hauptfenster zentrieren (dieselbe portable Rechnung wie beim F6-Fenster).
    EventLayoutRect work{};
    EventLayoutRect owner{};
    RECT mr;
    GetWindowRect(g.main, &mr);
    owner = { mr.left, mr.top, mr.right, mr.bottom };
    HMONITOR monitor = MonitorFromWindow(g.main, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{ sizeof(mi), {}, {}, 0 };
    if (monitor && GetMonitorInfoW(monitor, &mi))
        work = { mi.rcWork.left, mi.rcWork.top, mi.rcWork.right, mi.rcWork.bottom };
    else
        work = owner;
    // B5: Rand-Resize und Fenster-Scrollleisten. Die Leisten kosten Platz,
    // den AdjustWindowRectEx nicht mitrechnet - sonst fehlen unten rechts
    // genau die Knöpfe, die man erreichen will.
    const DWORD db_style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME |
                           WS_MAXIMIZEBOX | WS_VSCROLL | WS_HSCROLL;
    const unsigned dpi = ui_dpi();
    const int scroll_w = GetSystemMetricsForDpi(SM_CXVSCROLL, dpi);
    const int scroll_h = GetSystemMetricsForDpi(SM_CYHSCROLL, dpi);
    const EventLayoutRect fit = event_layout_center(work, owner,
        ui_px(DATABASE_WINDOW_WIDTH) + scroll_w, ui_px(DATABASE_WINDOW_HEIGHT) + scroll_h);

    g_db.win = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RuneEditorDbDlg",
                               L"Datenbank - Rune3D (13 Register wie RPG Maker XP)",
                               db_style,
                               fit.left, fit.top, fit.right - fit.left, fit.bottom - fit.top,
                               g.main, nullptr, GetModuleHandleW(nullptr), nullptr);

    if (!g_db.win) return;
    // Der Ausschnitt kennt die feste Inhaltsfläche (96-DPI) und trägt alle
    // Kinder; damit funktionieren Scrollen, Rad, Resize und DPI-Wechsel.
    event_view_init(g_db.view, dpi, ui_dialog_font());
    g_db.view.content_width = DATABASE_CLIENT_WIDTH;
    g_db.view.content_height = DATABASE_CLIENT_HEIGHT;
    g_db.view.ready = true;
    if (!db_load()) { DestroyWindow(g_db.win); return; }

    const DatabaseLayout layout = database_layout(DB_MAX_ROWS, false);

    // Registerkarten: 13 Bereiche in XP-Reihenfolge. TCS_MULTILINE bricht bei
    // wenig Breite (oder hoher DPI) in mehrere Zeilen um statt zu schneiden.
    g_db.tabs = db_control(WC_TABCONTROLW, nullptr, WS_CLIPSIBLINGS | TCS_MULTILINE | TCS_FOCUSNEVER,
                           layout.tabs.x, layout.tabs.y, layout.tabs.w, layout.tabs.h, IDDB_TABS);
    // B5: hinter den 13 XP-Bereichen folgen Schalter und Variablen (999 Nummern).
    for (int i = 0; i < DB_TAB_COUNT; ++i) {
        const std::wstring label = utf8_to_wide(database_numbered_tab(i)
            ? database_numbered_label(i) : database_area(i).label);
        TCITEMW item{};
        item.mask = TCIF_TEXT;
        item.pszText = const_cast<wchar_t*>(label.c_str());
        TabCtrl_InsertItem(g_db.tabs, i, &item);
    }

    g_db.lbl_info = db_control(L"Static", L"", 0, layout.info.x, layout.info.y,
                               layout.info.w, layout.info.h, IDDB_INFO);
    db_control(L"Static", L"Startgold:", 0, layout.gold_label.x, layout.gold_label.y,
               layout.gold_label.w, layout.gold_label.h, 0);
    g_db.ed_gold = db_control(L"Edit", L"0", WS_BORDER | ES_RIGHT | ES_AUTOHSCROLL,
                              layout.gold.x, layout.gold.y, layout.gold.w, layout.gold.h, IDDB_GOLD);

    // Liste links
    g_db.list = db_control(L"ListBox", nullptr,
                           WS_VSCROLL | WS_BORDER | LBS_NOTIFY | LBS_HASSTRINGS,
                           layout.list.x, layout.list.y, layout.list.w, layout.list.h, IDDB_LIST);
    db_control(L"Button", L"Neu", BS_PUSHBUTTON, layout.button_new.x, layout.button_new.y,
               layout.button_new.w, layout.button_new.h, IDDB_NEW);
    db_control(L"Button", L"Löschen", BS_PUSHBUTTON, layout.button_delete.x, layout.button_delete.y,
               layout.button_delete.w, layout.button_delete.h, IDDB_DEL);
    db_control(L"Button", L"Anzahl…", BS_PUSHBUTTON, layout.button_max.x, layout.button_max.y,
               layout.button_max.w, layout.button_max.h, IDDB_MAX);
    db_control(L"Button", L"Schließen", BS_PUSHBUTTON, layout.button_close.x, layout.button_close.y,
               layout.button_close.w, layout.button_close.h, IDDB_CLOSE);

    // Formular rechts: zwei Spalten mit je acht Zeilen (Position setzt
    // db_form_layout je Register, weil das JSON-Feld herausgerechnet wird).
    for (int i = 0; i < DB_MAX_ROWS; ++i) {
        const DatabaseRect& l = layout.label[i];
        const DatabaseRect& f = layout.field[i];
        g_db.lbl[i] = db_control(L"Static", L"", 0, l.x, l.y, l.w, l.h, IDDB_L1 + i);
        g_db.ed[i] = db_control(L"Edit", nullptr, WS_BORDER | ES_LEFT | ES_AUTOHSCROLL,
                                f.x, f.y, f.w, f.h, IDDB_F1 + i);
        // B5: Dropdown für Auswahlfelder (gleiche ID wie das Edit-Feld; nur eines
        // ist je Register sichtbar). Editierbarer Typ erhält den Textfluss.
        g_db.cb[i] = db_control(L"ComboBox", nullptr,
                                CBS_DROPDOWN | WS_VSCROLL | WS_BORDER | WS_TABSTOP,
                                f.x, f.y, f.w, f.h + 132, IDDB_F1 + i);
    }

    // Großes JSON-Feld für verschachtelte Daten (Befehle gemeinsamer Events).
    g_db.lbl_big = db_control(L"Static", L"", 0, layout.big_label.x, layout.big_label.y,
                              layout.big_label.w, layout.big_label.h, IDDB_BIGLBL);
    g_db.big = db_control(L"Edit", nullptr,
                          WS_BORDER | WS_VSCROLL | WS_HSCROLL | ES_LEFT | ES_MULTILINE |
                          ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN,
                          layout.big.x, layout.big.y, layout.big.w, layout.big.h, IDDB_BIG);

    g_db.lbl_hint = db_control(L"Static", L"", 0, layout.hint.x, layout.hint.y,
                               layout.hint.w, layout.hint.h, IDDB_HINT);
    g_db.lbl_status = db_control(L"Static", L"", 0, layout.status.x, layout.status.y,
                                 layout.status.w, layout.status.h, IDDB_STATUS);
    db_control(L"Button", L"Speichern", BS_PUSHBUTTON, layout.button_save.x, layout.button_save.y,
               layout.button_save.w, layout.button_save.h, IDDB_SAVE);
    db_control(L"Button", L"Neu laden", BS_PUSHBUTTON, layout.button_reload.x, layout.button_reload.y,
               layout.button_reload.w, layout.button_reload.h, IDDB_RELOAD);

    g_db.tab = 0;
    g_db.big_row = -1;
    const JsonValue* actors = db_array("actors");
    g_db.sel = actors && !actors->arr.empty() ? 0 : -1;
    TabCtrl_SetCurSel(g_db.tabs, 0);
    db_refresh();

    tooltip_attach(g_db.win);   // B9
    ShowWindow(g_db.win, SW_SHOW);
    SetForegroundWindow(g_db.win);
}

bool database_editor_open() {
    return g_db.win != nullptr;
}

bool database_editor_focused() {
    if (!g_db.win) return false;
    HWND fg = GetForegroundWindow();
    return fg == g_db.win || (fg && IsChild(g_db.win, fg));
}

// ============================================================================
//  Etappe 44: XP-Befehlsauswahl (drei Registerkarten) — Implementation.
//  Eingebunden nach ui_px/utf8_to_wide/g_ev/event_layout_center; der Dialog
//  nutzt dieselbe portable Fensterrechnung wie der Datenbank-Dialog.
// ============================================================================
#include "editor/event_command_dialog_win.h"
#include "editor/event_command_settings_win.h"
// B8: Playtest-Optionen. Braucht g/ui_px/control_text/map_props_number und die
// portablen playtest_options.h/playtest_layout.h (oben auf Dateiebene).
#include "editor/playtest_dialog_win.h"
// B9: Hilfe mit Kürzel-Übersicht und sichtbarer Undo-Verlauf. Brauchen g,
// ui_px, control_text, status_mode, undo_action/redo_action; die portablen
// Kerne (help_text/shortcut_catalog/help_layout/undo_history) liegen oben.
#include "editor/help_dialog_win.h"
#include "editor/undo_history_win.h"
// B9: Farben der 3D-Marker. Braucht g.settings, settings_save, ui_px;
// editor_colors.h/colors_layout.h liegen oben auf Dateiebene.
#include "editor/colors_dialog_win.h"
// B9: geführter Erststart. Braucht g.project_dir/map_files/map_root und die
// Menü-Kennungen; first_run.h/first_run_layout.h liegen oben auf Dateiebene.
#include "editor/first_run_dialog_win.h"

// ============================================================================
//  Etappe 17h: Sound-Test + Playtest
//
//  Der Editor linkt die Sound-Engine (waveOut) mit; die Spiel-Sounds werden
//  beim Boot in Ruby angemeldet (game/editor/boot.rb -> Sounds.register_all).
//  Der Sound-Test-Dialog listet sie und spielt sie ab. "Playtest starten"
//  speichert die Karte und startet Rune3D.exe als eigenen Prozess.
// ============================================================================
enum {
    IDSND_LIST     = 8101,
    IDSND_PLAY     = 8102,
    IDSND_LOOP     = 8103,   // Musik als Dauerschleife an/aus
    IDSND_STOP     = 8104,
    IDSND_VOL      = 8105,
    IDSND_CLOSE    = 8106,
    IDSND_STATUS   = 8107,
};

// Dieselben Namen wie game/engine/sounds.rb (Sounds.register_all).
const wchar_t* const SND_NAMES[7] = {
    L"schritt", L"klick", L"jingle", L"ablehnen", L"sprung", L"landung", L"musik"
};

struct SoundDlgState {
    HWND win = nullptr;
    HWND list = nullptr;
    HWND ed_vol = nullptr;
    HWND lbl_status = nullptr;
    bool musik_loop = false;   // Loop-Zustand lässt sich nicht abfragen
};
static SoundDlgState g_snd;

void snd_status(const std::string& text) {
    if (g_snd.lbl_status)
        SetWindowTextW(g_snd.lbl_status, utf8_to_wide(text).c_str());
}

float snd_volume() {
    if (!g_snd.ed_vol) return 1.0f;
    wchar_t buf[32];
    buf[0] = 0;
    GetWindowTextW(g_snd.ed_vol, buf, 32);
    const std::string s8 = wide_to_utf8(buf);
    const float v = static_cast<float>(std::atof(s8.c_str()));
    return (v > 0.0f && v <= 1.0f) ? v : 1.0f;
}

void snd_play_selected() {
    const int sel = static_cast<int>(
        SendMessageW(g_snd.list, LB_GETCURSEL, 0, 0));
    if (sel < 0 || sel >= 7) {
        snd_status("Kein Sound ausgewählt");
        return;
    }
    wchar_t wname[32];
    wname[0] = 0;
    SendMessageW(g_snd.list, LB_GETTEXT, sel,
                 reinterpret_cast<LPARAM>(wname));
    const std::string name = wide_to_utf8(wname);
    core::sound::play(name, snd_volume());
    snd_status(std::string("Spiele: ") + name);
}

void snd_toggle_loop() {
    // Musik ist der einzige Loop-Sound des Spiels.
    if (g_snd.musik_loop) {
        core::sound::stop("musik");
        g_snd.musik_loop = false;
        snd_status("Musik gestoppt");
    } else {
        core::sound::loop("musik", snd_volume() * 0.6f);
        g_snd.musik_loop = true;
        snd_status("Musik als Schleife");
    }
}

LRESULT CALLBACK soundtest_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            if (id == IDSND_PLAY) snd_play_selected();
            else if (id == IDSND_LOOP) snd_toggle_loop();
            else if (id == IDSND_STOP) {
                core::sound::stop("musik");
                snd_status("Gestoppt");
            }
            else if (id == IDSND_CLOSE) DestroyWindow(h);
            return 0;
        }
        case WM_CLOSE:
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            if (g_snd.win == h) {
                g_snd.win = nullptr;
                g_snd.list = nullptr;
                g_snd.ed_vol = nullptr;
                g_snd.lbl_status = nullptr;
                core::sound::stop("musik");
            }
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void open_soundtest_dialog() {
    if (g_snd.win) {
        SetForegroundWindow(g_snd.win);
        return;
    }

    WNDCLASSW wc{};
    wc.lpfnWndProc = soundtest_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorSoundDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    RECT mr;
    GetWindowRect(g.main, &mr);
    const DWORD snd_style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    int snd_w = 0, snd_h = 0;
    dialog_client_to_outer(snd_style, WS_EX_DLGMODALFRAME, ui_dpi(),
                           dialog_scale(360, ui_dpi()), dialog_scale(380, ui_dpi()),
                           snd_w, snd_h);
    g_snd.win = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RuneEditorSoundDlg",
                                L"Sound-Test", snd_style,
                                mr.left + ui_px(260), mr.top + ui_px(120), snd_w, snd_h,
                                g.main, nullptr, GetModuleHandleW(nullptr), nullptr);

    auto ctl = [&](const wchar_t* cls, const wchar_t* text, DWORD style,
                   int x, int y, int w, int h, int id) {
        HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                                 ui_px(x), ui_px(y), ui_px(w), ui_px(h), g_snd.win,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                 GetModuleHandleW(nullptr), nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui_dialog_font()), TRUE);
        return c;
    };

    ctl(L"Static", L"SOUND-DATEIEN", 0, 12, 8, 200, 20, 0);
    g_snd.list = ctl(L"ListBox", nullptr,
                     WS_VSCROLL | WS_BORDER | LBS_NOTIFY | LBS_HASSTRINGS,
                     12, 30, 200, 240, IDSND_LIST);
    for (const wchar_t* n : SND_NAMES) {
        SendMessageW(g_snd.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(n));
    }
    SendMessageW(g_snd.list, LB_SETCURSEL, 2, 0);   // jingle

    ctl(L"Static", L"Lautstärke (0.0-1.0)", 0, 224, 33, 120, 20, 0);
    g_snd.ed_vol = ctl(L"Edit", L"1.0", WS_BORDER | ES_LEFT,
                       224, 54, 70, 24, IDSND_VOL);

    ctl(L"Button", L"Abspielen", BS_PUSHBUTTON, 224, 100, 110, 30, IDSND_PLAY);
    ctl(L"Button", L"Musik an/aus", BS_PUSHBUTTON, 224, 136, 110, 30, IDSND_LOOP);
    ctl(L"Button", L"Stopp", BS_PUSHBUTTON, 224, 172, 110, 30, IDSND_STOP);
    ctl(L"Button", L"Schließen", BS_PUSHBUTTON, 224, 300, 110, 28, IDSND_CLOSE);

    g_snd.lbl_status = ctl(L"Static", L"", 0, 12, 340, 330, 20, IDSND_STATUS);
    snd_status("Sound-Engine: " +
               std::string(core::sound::ready() ? "bereit" : "NICHT verfügbar"));

    tooltip_attach(g_snd.win);   // B9
    ShowWindow(g_snd.win, SW_SHOW);
    SetForegroundWindow(g_snd.win);
}

bool soundtest_focused() {
    if (!g_snd.win) return false;
    HWND fg = GetForegroundWindow();
    return fg == g_snd.win || (fg && IsChild(g_snd.win, fg));
}

// ============================================================================
//  Etappe 49: Playtest-Wächter
//
//  "Playtest starten" (F4) speichert die Karte und startet Rune3D.exe als
//  eigenen Prozess. Solange dieser läuft, zeigt ein eigenes Fenster
//  "Playtest läuft" und der Editor ist gesperrt (Hauptfenster und alle offenen
//  moduslosen Dialoge). Erst wenn der Prozess endet - oder der Nutzer "Playtest
//  beenden" drückt - wird der Editor wieder freigegeben. Die reine Zustands-
//  logik liegt in playtest_guard.h (kopflos getestet, tools/playtest_guard_test).
// ============================================================================
enum {
    IDPLAY_STOP  = 8121,   // Schaltfläche "Playtest beenden"
    IDPLAY_TIME  = 8122,   // Laufzeit-Anzeige
    IDT_PLAYTEST = 8123,   // Timer: Prozess beobachten + Laufzeit anzeigen
};

struct PlaytestState {
    PlaytestGuard guard;
    HWND win = nullptr;
    HWND lbl_time = nullptr;
    HANDLE process = nullptr;
    ULONGLONG start_tick = 0;
    std::vector<HWND> locked;   // zuvor aktive Editorfenster (zum Entsperren)
};
static PlaytestState g_play;

bool playtest_running() { return g_play.guard.running(); }

void playtest_update_time() {
    if (!g_play.lbl_time) return;
    const long long secs = static_cast<long long>((GetTickCount64() - g_play.start_tick) / 1000);
    const std::wstring line = L"Laufzeit: " + utf8_to_wide(playtest_elapsed_text(secs));
    SetWindowTextW(g_play.lbl_time, line.c_str());
}

// Editor entsperren, Fenster schließen, Prozesshandle freigeben. Idempotent:
// nur aktiv, solange der Wächter einen Lauf meldet.
void playtest_finish() {
    if (!g_play.guard.running()) return;
    DWORD exit_code = 0;
    if (g_play.process) {
        GetExitCodeProcess(g_play.process, &exit_code);
        CloseHandle(g_play.process);
        g_play.process = nullptr;
    }
    // Erst freigeben, dann das Statusfenster zerstören. Umgekehrt entsteht ein
    // Zeitfenster, in dem das Fenster schon weg, der Editor aber noch gesperrt
    // ist — wer (wie der UI-Smoke) prozessübergreifend auf das Fensterende
    // wartet, sieht dann einen gesperrten Editor. Diese Reihenfolge macht das
    // Fensterende zu einem verlässlichen Zeichen für „Editor ist bedienbar“.
    for (HWND win : g_play.locked) if (IsWindow(win)) EnableWindow(win, TRUE);
    g_play.locked.clear();
    g_play.guard.finish();
    EnableWindow(g.main, TRUE);
    if (g_play.win) {
        HWND win = g_play.win;
        g_play.win = nullptr;
        g_play.lbl_time = nullptr;
        KillTimer(win, IDT_PLAYTEST);
        DestroyWindow(win);
    }
    SetForegroundWindow(g.main);
    core::log_info("Playtest beendet (Exit-Code " + std::to_string(exit_code) + ")");
    status_mode(L"Playtest beendet - Editor wieder bedienbar");
}

// "Playtest beenden": Spielprozess hart beenden und den Editor freigeben.
void playtest_stop() {
    if (!g_play.guard.running()) return;
    if (g_play.process) TerminateProcess(g_play.process, 0);
    playtest_finish();
}

LRESULT CALLBACK playtest_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_COMMAND:
            if (LOWORD(wp) == IDPLAY_STOP) { playtest_stop(); return 0; }
            break;
        case WM_TIMER:
            if (wp == IDT_PLAYTEST) {
                playtest_update_time();
                if (g_play.process && WaitForSingleObject(g_play.process, 0) == WAIT_OBJECT_0)
                    playtest_finish();
                return 0;
            }
            break;
        case WM_CLOSE:
            // Schließen beendet den Playtest; sonst bliebe der Editor gesperrt.
            playtest_stop();
            return 0;
        case WM_DESTROY:
            if (g_play.win == h) { g_play.win = nullptr; g_play.lbl_time = nullptr; }
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// Sperrfenster öffnen und den Editor sperren. Übernimmt das Prozesshandle bei
// Erfolg; bei Misserfolg bleibt es beim Aufrufer (der es schließen muss).
bool open_playtest_window(HANDLE process, const std::string& project, const std::string& map) {
    if (!g_play.guard.start()) return false;
    g_play.process = process;
    g_play.start_tick = GetTickCount64();

    // Hauptfenster und alle offenen moduslosen Editorfenster sperren. Der
    // Statusdialog wird erst danach erzeugt und bleibt als einziges bedienbar.
    DataPromptWindows lock{};
    lock.owner = nullptr;   // auch das Hauptfenster selbst sammeln
    if (EnumThreadWindows(GetCurrentThreadId(), collect_data_prompt_windows,
                          reinterpret_cast<LPARAM>(&lock)) && !lock.failed) {
        try { g_play.locked = lock.disabled; }
        catch (...) { g_play.locked.clear(); }
    }
    for (HWND win : g_play.locked) EnableWindow(win, FALSE);
    EnableWindow(g.main, FALSE);

    WNDCLASSW wc{};
    wc.lpfnWndProc = playtest_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RuneEditorPlaytestDlg";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    RECT mr{};
    GetWindowRect(g.main, &mr);
    const int width = ui_px(400), height = ui_px(226);
    g_play.win = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RuneEditorPlaytestDlg",
                                 L"Playtest läuft", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                                 mr.left + (mr.right - mr.left - width) / 2,
                                 mr.top + ui_px(140), width, height,
                                 g.main, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!g_play.win) {
        // Fenster fehlt: Editor nicht gesperrt lassen, Lauf zurücknehmen.
        for (HWND win : g_play.locked) if (IsWindow(win)) EnableWindow(win, TRUE);
        g_play.locked.clear();
        EnableWindow(g.main, TRUE);
        g_play.process = nullptr;
        g_play.guard.finish();
        core::log_warn("Playtest-Fenster konnte nicht erzeugt werden");
        return false;
    }

    auto ctl = [&](const wchar_t* cls, const wchar_t* text, DWORD style,
                   int x, int y, int w, int hh, int id) {
        HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                                 ui_px(x), ui_px(y), ui_px(w), ui_px(hh), g_play.win,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                 GetModuleHandleW(nullptr), nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui_dialog_font()), TRUE);
        return c;
    };

    ctl(L"Static", L"Rune3D.exe läuft als eigener Prozess.", 0, 12, 10, 376, 18, 0);
    const std::wstring proj = L"Projekt: " + utf8_to_wide(project);
    ctl(L"Static", proj.c_str(), 0, 12, 30, 376, 18, 0);
    const std::wstring karte = L"Karte: " + utf8_to_wide(playtest_map_label(map));
    ctl(L"Static", karte.c_str(), 0, 12, 50, 376, 18, 0);
    g_play.lbl_time = ctl(L"Static", L"Laufzeit: 0:00", 0, 12, 70, 376, 18, IDPLAY_TIME);
    // B8: Die aktiven Optionen stehen sichtbar im Fenster - sonst ist beim
    // Kampf-Test ohne Titelbild unklar, warum das Spiel anders startet.
    const std::wstring optionen = L"Optionen: " +
        utf8_to_wide(playtest_options_summary(g.settings.playtest, map));
    ctl(L"Static", optionen.c_str(), 0, 12, 94, 376, 34, 0);
    ctl(L"Static", L"Der Editor ist gesperrt, bis der Playtest endet.", 0, 12, 130, 376, 18, 0);
    ctl(L"Button", L"Playtest beenden", BS_PUSHBUTTON, 12, 156, 170, 30, IDPLAY_STOP);

    tooltip_attach(g_play.win);   // B9
    ShowWindow(g_play.win, SW_SHOW);
    SetForegroundWindow(g_play.win);
    SetTimer(g_play.win, IDT_PLAYTEST, 250, nullptr);
    playtest_update_time();
    return true;
}

// Ausgewählte Karte speichern und im eigenen Spielprozess testen.
void start_playtest() {
    // Etappe 49: läuft bereits ein Playtest, nur dessen Fenster nach vorn holen.
    if (playtest_running()) {
        if (g_play.win) SetForegroundWindow(g_play.win);
        return;
    }
    // B8: Die Optionen entscheiden, welche Karte geprüft/gespeichert wird.
    // CurrentMap ist der bisherige Weg (aktuelle Editor-Karte speichern).
    const PlaytestOptions options = g.settings.playtest;
    const PlaytestCheck option_check = playtest_options_check(options);
    if (!option_check.ok) {
        data_prompt(g.main, utf8_to_wide(option_check.error).c_str(),
                    L"Playtest-Optionen", MB_OK | MB_ICONWARNING);
        return;
    }
    // Die aktuelle Editor-Karte wird gespeichert, wenn sie die Zielkarte ist -
    // auch bei ausdrücklich gewählter Karte. Nur eine FREMDE Karte wird nicht
    // gespeichert: sie hat keine ungesicherten Änderungen im Editor.
    std::string current_id;
    if (g.cur_map >= 0 && static_cast<std::size_t>(g.cur_map) < g.map_files.size())
        playtest_map_id(g.map_files[static_cast<std::size_t>(g.cur_map)], current_id);
    std::string map_id;
    if (options.map_choice == PlaytestMapChoice::Named) map_id = options.map;
    else if (options.map_choice == PlaytestMapChoice::ProjectStart) map_id.clear();
    else map_id = current_id;
    const bool ziel_ist_geladen = options.map_choice != PlaytestMapChoice::ProjectStart &&
                                  !current_id.empty() && map_id == current_id;
    if (ziel_ist_geladen) {
        const int map_index = g.cur_map;
        if (map_index < 0 || map_index >= static_cast<int>(g.map_files.size()) ||
            !playtest_map_id(g.map_files[map_index], map_id)) {
            data_prompt(g.main, L"Die ausgewählte Karte hat keine gültige Karten-ID. "
                                L"Playtest abgebrochen.",
                        L"RuneEditor", MB_OK | MB_ICONERROR);
            return;
        }
        const std::string map_file = g.map_files[map_index];
        const std::uint64_t map_epoch = g.map_epoch, project_epoch = g.project_epoch;
        if (!save_map()) {
            data_prompt(g.main, L"Karte konnte nicht gespeichert werden - "
                                L"Playtest abgebrochen.",
                        L"RuneEditor", MB_OK | MB_ICONERROR);
            return;
        }
        // Rückfragen pumpen Nachrichten. Nur die tatsächlich gespeicherte
        // Karte des ursprünglichen Projekts darf an den Kindprozess gehen.
        if (g.project_epoch != project_epoch || g.map_epoch != map_epoch ||
            g.cur_map != map_index || map_index >= static_cast<int>(g.map_files.size()) ||
            g.map_files[map_index] != map_file) {
            data_prompt(g.main, L"Projekt oder Karte haben sich beim Speichern geändert. "
                                L"Playtest abgebrochen.",
                        L"RuneEditor", MB_OK | MB_ICONERROR);
            return;
        }
    }

    std::wstring exe, args, cwd;
    if (!playtest_command_options(g.root, g.project_name, map_id, options, exe, args, cwd)) {
        data_prompt(g.main, L"Rune3D.exe wurde nicht gefunden oder Projekt-/Kartenname ist ungültig. "
                            L"Bitte den Build und die Auswahl prüfen.",
                    L"RuneEditor", MB_OK | MB_ICONERROR);
        return;
    }
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    // Auch nach einem Dateidialog explizit mit der Engine-Wurzel starten.
    if (!CreateProcessW(exe.c_str(), args.data(), nullptr, nullptr, FALSE,
                        0, nullptr, cwd.c_str(), &si, &pi)) {
        data_prompt(g.main, L"Rune3D.exe konnte nicht gestartet werden. "
                            L"Zuerst build.ps1 ausführen.",
                    L"RuneEditor", MB_OK | MB_ICONERROR);
        return;
    }
    CloseHandle(pi.hThread);
    // Etappe 49: Prozesshandle behalten und den Editor sperren, bis das Spiel
    // endet. Schlägt das Fenster fehl, läuft das Spiel unbetreut weiter.
    if (!open_playtest_window(pi.hProcess, g.project_name, map_id))
        CloseHandle(pi.hProcess);
    // B9: Der Playtest-Schritt ist nicht aus Dateien ableitbar - merken.
    if (!g.settings.first_run.playtest_done) {
        g.settings.first_run.playtest_done = true;
        settings_save();
        first_run_refresh();
    }
    core::log_info("Playtest gestartet: Projekt " + g.project_name +
                   (map_id.empty() ? " (Projekt-Startkarte)" : ", Karte " + map_id) +
                   " | " + playtest_options_summary(options, map_id));
}

// B8: Optionen einstellen (Umschalt+F4). "Starten" übernimmt und startet,
// "Nur speichern" übernimmt ohne Start. Gespeichert wird in editor_settings.json.
void open_playtest_options() {
    if (playtest_running()) {
        if (g_play.win) SetForegroundWindow(g_play.win);
        return;
    }
    std::string current_map;
    if (g.cur_map >= 0 && static_cast<std::size_t>(g.cur_map) < g.map_files.size())
        playtest_map_id(g.map_files[static_cast<std::size_t>(g.cur_map)], current_map);
    PlaytestOptions options = g.settings.playtest;
    bool start = false;
    if (!open_playtest_options_dialog(options, start, current_map)) return;
    g.settings.playtest = options;
    settings_save();
    status_mode(utf8_to_wide("Playtest-Optionen: " +
                             playtest_options_summary(options, current_map)).c_str());
    if (start) start_playtest();
}

} // namespace rune::editor

int main(int argc, char** argv) {
    using namespace rune::editor;
    using namespace rune;

    const HINSTANCE hInst = GetModuleHandleW(nullptr);

    // Etappe 18a: scharfe Darstellung auf hohen DPI-Einstellungen
    // (ohne das skaliert Windows Fonts und Viewport unscharb).
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    // Etappe 18b: --project <name> wie beim Spiel; ohne Angabe wird der
    // Merker log/last_project.txt geladen, sonst "dorf".
    std::string cli_project;
    if (core::win_project_cli::current_project(cli_project) == core::win_project_cli::ProjectArgument::Invalid) {
        std::fprintf(stderr, "FEHLER: Ungültiges oder fehlendes --project-Argument\n");
        return 1;
    }

    g.root = find_root();
    if (g.root.empty() || !core::win_path::set_current_directory(g.root)) {
        std::fprintf(stderr, "FEHLER: Engine-Wurzel nicht zugänglich\n");
        return 1;
    }
    CreateDirectoryW(L"log", nullptr);
    core::log_open("log\\editor.log");
    core::log_info("=== RuneEditor startet ===");
    core::log_info("Wurzel: " + g.root);
    // B1/B9: gemerkte Aufteilung/Fensterplatz/Projektverlauf laden.
    settings_load();

    // Etappe 19f: Daten-Check mit klarem Hinweis (siehe main.cpp). Ohne
    // game/-Ordner fehlt dem Editor boot.rb (Ruby-Szene), prefabs.json und
    // das Projekt dorf - die drei Folgefehler wirken sonst unerklärlich.
    if (!core::win_path::path_exists(g.root + "\\game")) {
        core::log_error(
            "Engine-Daten fehlen: kein game/-Ordner unter der Wurzel. "
            "Bitte den KOMPLETTEN Build entpacken (EXEs + game/ + projekte/ "
            "in einen Ordner) - einzelne EXEs finden ihre Daten nicht.");
    }

    // WIC (Bildimport) braucht COM; D3D und Ruby stören sich nicht daran.
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    // Kopfloser Import für Tests/Werkzeuge:
    //   RuneEditor.exe --import-tex <bild> [name]
    if (argc >= 2 && std::string(argv[1]) == "--import-tex") {
        int wide_argc = 0;
        wchar_t** wide_argv = CommandLineToArgvW(GetCommandLineW(), &wide_argc);
        bool valid = wide_argv && wide_argc >= 3;
        std::wstring project = L"dorf";
        std::string source, name;
        bool named = false;
        if (valid) valid = assets::to_utf8(wide_argv[2], source);
        for (int i = 3; valid && i < wide_argc; ++i) {
            const std::wstring arg = wide_argv[i];
            if (arg == L"--project") {
                if (++i >= wide_argc) { valid = false; break; }
                project = wide_argv[i];
            } else if (!named && arg.rfind(L"--", 0) != 0) {
                valid = assets::to_utf8(arg, name);
                named = true;
            } else valid = false;
        }
        if (wide_argv) LocalFree(wide_argv);
        valid = valid && assets::component(project);
        if (!valid) {
            std::fprintf(stderr, "FEHLER: --import-tex <bild> [name] [--project <projekt>]\n");
            CoUninitialize();
            core::log_close();
            return 1;
        }
        g_material_cli_project = project;
        assets::to_utf8(project, g.project_name);
        g.project_dir = g.root + "\\projekte\\" + g.project_name + "\\data";
        mat_load();
        const bool ok = mat_import_file(source, name);
        if (ok) std::printf("OK: Textur '%s' importiert\n", name.c_str());
        else    std::printf("FEHLER: Import fehlgeschlagen: %s\n", g_material_error.c_str());
        CoUninitialize();
        core::log_close();
        return ok ? 0 : 1;
    }

    // Gemeinsame Steuerelemente (Win32-Design)
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_STANDARD_CLASSES | ICC_BAR_CLASSES |
                                             ICC_TREEVIEW_CLASSES | ICC_TAB_CLASSES |
                                             ICC_LISTVIEW_CLASSES };
    InitCommonControlsEx(&icc);

    g.font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                         CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

    // Menü
    g.menu = CreateMenu();
    HMENU file_menu = CreatePopupMenu();
    AppendMenuW(file_menu, MF_STRING, ID_MENU_SAVE, L"Karte speichern\tStrg+S");
    AppendMenuW(file_menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(file_menu, MF_STRING, ID_MENU_PROJECT, L"Projekt wechseln...");
    AppendMenuW(file_menu, MF_SEPARATOR, 0, nullptr);
    // B8: F4 war nur in der Werkzeugleiste; im Menü steht es jetzt samt Optionen.
    AppendMenuW(file_menu, MF_STRING, ID_MENU_PLAYTEST, L"Playtest starten\tF4");
    AppendMenuW(file_menu, MF_STRING, ID_MENU_PLAYTEST_OPTIONS,
                L"Playtest-Optionen...\tUmschalt+F4");
    AppendMenuW(file_menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(file_menu, MF_STRING, ID_MENU_EXIT, L"Beenden");
    HMENU map_menu = CreatePopupMenu();     // Karten werden dynamisch angehängt
    g.menu_map = map_menu;
    AppendMenuW(map_menu, MF_STRING, ID_MENU_MAPNEW, L"Neue Karte...");
    AppendMenuW(map_menu, MF_STRING, ID_MENU_MAPPROPS, L"Eigenschaften...\tF2");
    AppendMenuW(map_menu, MF_STRING, ID_MENU_MAPDEL, L"Karte löschen");
    // Kartenliste hängt refresh_map_menu() samt Trennlinie dynamisch an.
    // Etappe 38: Events/Scripts/Datenbank/Werkzeuge als eigene Menüs entfernt.
    // F5/F6/F9/F11 und die Toolbar-Symbole bleiben die einzigen Wege; ein
    // Event wird nur über die Event-/NPC-Liste bzw. den Marker geöffnet.
    HMENU tex_menu = CreatePopupMenu();
    AppendMenuW(tex_menu, MF_STRING, ID_MENU_IMPORT_TEX, L"Grafik importieren...");
    AppendMenuW(tex_menu, MF_STRING, ID_MENU_TILESET, L"Tileset-Editor...\tF7");
    AppendMenuW(tex_menu, MF_STRING, ID_MENU_MATERIALS, L"Materialbase...\tF3");
    HMENU view_menu = CreatePopupMenu();
    AppendMenuW(view_menu, MF_STRING, ID_MENU_TOP_DOWN, L"Orthografische Draufsicht\tStrg+0");
    AppendMenuW(view_menu, MF_STRING, ID_MENU_FOCUS_SELECTION, L"Auswahl zentrieren\tF");
    AppendMenuW(view_menu, MF_STRING, ID_MENU_RESETCAM, L"Kamera zurücksetzen");
    sync_top_down_menu();
    AppendMenuW(view_menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(view_menu, MF_STRING, ID_MENU_MAPS_MORE, L"Kartenbereich vergrößern");
    AppendMenuW(view_menu, MF_STRING, ID_MENU_PALETTE_MORE, L"Palette vergrößern");
    AppendMenuW(view_menu, MF_STRING, ID_MENU_LAYOUT_RESET, L"Aufteilung zurücksetzen");
    AppendMenuW(view_menu, MF_STRING, ID_MENU_SIDE_WIDER, L"Seitenleisten breiter");
    AppendMenuW(view_menu, MF_STRING, ID_MENU_SIDE_NARROWER, L"Seitenleisten schmaler");
    AppendMenuW(view_menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(view_menu, MF_STRING, ID_MENU_INSPECTOR, L"Inspektor anzeigen");
    CheckMenuItem(view_menu, ID_MENU_INSPECTOR,
                  g.settings.inspector_visible ? MF_CHECKED : MF_UNCHECKED);
    AppendMenuW(view_menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(view_menu, MF_STRING, ID_MENU_LOG, L"Log anzeigen...");   // B8
    AppendMenuW(view_menu, MF_STRING, ID_MENU_UNDO_HISTORY,
                L"Verlauf (Rückgängig)...\tStrg+Umschalt+H");   // B9
    AppendMenuW(view_menu, MF_STRING, ID_MENU_COLORS, L"Farben...");   // B9
    // Etappe 30: Bedienhinweise stehen in Hilfe > Bedienung (F1), nicht als
    // ausgegraute Pseudo-Menüeinträge.
    // Etappe 30: „Modus“ und „Maßstab“ wie im RPG Maker XP (Ebenen 1-3 +
    // Ereignisebene, Zoom 1/1-1/4), in 3D übersetzt. F5-F8 bleiben die
    // bestehenden Rune3D-Dialoge; die Modi haben deshalb keine F-Tasten.
    HMENU layer_menu = CreatePopupMenu();
    g.menu_layer = layer_menu;
    AppendMenuW(layer_menu, MF_STRING, ID_MENU_LAYER_TERRAIN, L"&Gelände (XP: Ebene 1 – Boden/Höhe)");
    AppendMenuW(layer_menu, MF_STRING, ID_MENU_LAYER_OBJECTS, L"&Objekte (XP: Ebene 2/3)");
    AppendMenuW(layer_menu, MF_STRING, ID_MENU_LAYER_EVENTS, L"&Events (XP: Ereignisebene)");
    // B2: Menü „Zeichnen" wie XP (Stift/Rechteck/Ellipse), synchron zur Toolbar.
    HMENU draw_menu = CreatePopupMenu();
    g.menu_draw = draw_menu;
    AppendMenuW(draw_menu, MF_STRING, IDC_BTN_SHAPE_PEN, L"&Stift (freier Strich)");
    AppendMenuW(draw_menu, MF_STRING, IDC_BTN_SHAPE_RECT, L"&Rechteck aufziehen");
    AppendMenuW(draw_menu, MF_STRING, IDC_BTN_SHAPE_ELLIPSE, L"&Ellipse aufziehen");
    AppendMenuW(draw_menu, MF_STRING, IDC_BTN_SHAPE_FILL, L"&Füllen (Boden ganze Karte)");
    CheckMenuRadioItem(draw_menu, IDC_BTN_SHAPE_PEN, IDC_BTN_SHAPE_FILL,
                       IDC_BTN_SHAPE_PEN + static_cast<int>(g.brush_shape), MF_BYCOMMAND);
    HMENU scale_menu = CreatePopupMenu();
    g.menu_scale = scale_menu;
    AppendMenuW(scale_menu, MF_STRING, ID_MENU_SCALE_NEAR, L"1/1 &nah");
    AppendMenuW(scale_menu, MF_STRING, ID_MENU_SCALE_MID, L"1/2 &mittel");
    AppendMenuW(scale_menu, MF_STRING, ID_MENU_SCALE_FAR, L"1/4 &weit");
    CheckMenuRadioItem(layer_menu, ID_MENU_LAYER_TERRAIN, ID_MENU_LAYER_EVENTS,
                       ID_MENU_LAYER_TERRAIN + static_cast<int>(g.layer), MF_BYCOMMAND);
    CheckMenuRadioItem(scale_menu, ID_MENU_SCALE_NEAR, ID_MENU_SCALE_FAR, ID_MENU_SCALE_MID, MF_BYCOMMAND);
    HMENU help_menu = CreatePopupMenu();
    AppendMenuW(help_menu, MF_STRING, ID_MENU_HELP, L"Bedienung...\tF1");
    AppendMenuW(help_menu, MF_STRING, ID_MENU_SHORTCUTS, L"Tastenkürzel...\tUmschalt+F1");
    AppendMenuW(help_menu, MF_STRING, ID_MENU_HELP_CONTEXT, L"Dialoge...");   // B9
    AppendMenuW(help_menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(help_menu, MF_STRING, ID_MENU_FIRST_RUN, L"Erste Schritte...");   // B9
    // B2: Menü „Bearbeiten" (Undo/Redo + Cut/Copy/Paste/Delete auf Karten-Marker).
    HMENU edit_menu = CreatePopupMenu();
    g.menu_edit = edit_menu;
    AppendMenuW(edit_menu, MF_STRING, ID_MENU_EDIT_UNDO, L"&Rückgängig\tStrg+Z");
    AppendMenuW(edit_menu, MF_STRING, ID_MENU_EDIT_REDO, L"&Wiederholen\tStrg+Y");
    AppendMenuW(edit_menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(edit_menu, MF_STRING, ID_MENU_EDIT_CUT, L"&Ausschneiden\tStrg+X");
    AppendMenuW(edit_menu, MF_STRING, ID_MENU_EDIT_COPY, L"&Kopieren\tStrg+C");
    AppendMenuW(edit_menu, MF_STRING, ID_MENU_EDIT_PASTE, L"&Einfügen\tStrg+V");
    AppendMenuW(edit_menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(edit_menu, MF_STRING, ID_MENU_EDIT_DELETE, L"&Löschen\tEntf");
    AppendMenuW(g.menu, MF_POPUP, reinterpret_cast<UINT_PTR>(file_menu), L"&Datei");
    AppendMenuW(g.menu, MF_POPUP, reinterpret_cast<UINT_PTR>(edit_menu), L"&Bearbeiten");
    AppendMenuW(g.menu, MF_POPUP, reinterpret_cast<UINT_PTR>(map_menu), L"&Karte");
    AppendMenuW(g.menu, MF_POPUP, reinterpret_cast<UINT_PTR>(layer_menu), L"&Modus");
    AppendMenuW(g.menu, MF_POPUP, reinterpret_cast<UINT_PTR>(draw_menu), L"&Zeichnen");
    AppendMenuW(g.menu, MF_POPUP, reinterpret_cast<UINT_PTR>(scale_menu), L"Maßs&tab");
    AppendMenuW(g.menu, MF_POPUP, reinterpret_cast<UINT_PTR>(tex_menu), L"&Grafik");
    AppendMenuW(g.menu, MF_POPUP, reinterpret_cast<UINT_PTR>(view_menu), L"&Ansicht");
    AppendMenuW(g.menu, MF_POPUP, reinterpret_cast<UINT_PTR>(help_menu), L"&Hilfe");

    // Etappe 19c: Kontextmenü für Viewport und Objektliste (Rechtsklick).
    g.ctx_obj = CreatePopupMenu();
    AppendMenuW(g.ctx_obj, MF_STRING, ID_CTX_PLACE, L"Objekt hier setzen");
    AppendMenuW(g.ctx_obj, MF_STRING, ID_CTX_FOCUS, L"Kamera darauf richten\tF");
    AppendMenuW(g.ctx_obj, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(g.ctx_obj, MF_STRING, ID_CTX_DUP, L"Objekt duplizieren\tStrg+D");
    AppendMenuW(g.ctx_obj, MF_STRING, ID_CTX_DROP_TERRAIN, L"Auf Gelände absetzen (Y-Versatz entfernen)");
    AppendMenuW(g.ctx_obj, MF_STRING, ID_CTX_DEL, L"Objekt löschen\tEntf");
    g.ctx_view = CreatePopupMenu();
    AppendMenuW(g.ctx_view, MF_STRING, ID_CTX_PLAYER_START, L"Spieler-Startposition hier setzen");
    AppendMenuW(g.ctx_view, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(g.ctx_view, MF_STRING, ID_CTX_PLACE, L"Objekt hier setzen");
    AppendMenuW(g.ctx_view, MF_STRING, ID_CTX_FOCUS, L"Kamera auf ausgewähltes Objekt richten\tF");
    AppendMenuW(g.ctx_view, MF_STRING, ID_CTX_DUP, L"Objekt duplizieren\tStrg+D");
    AppendMenuW(g.ctx_view, MF_STRING, ID_CTX_DROP_TERRAIN, L"Auf Gelände absetzen (Y-Versatz entfernen)");
    AppendMenuW(g.ctx_view, MF_STRING, ID_CTX_DEL, L"Objekt löschen\tEntf");
    // B4: Event-/NPC-Kontextmenü. Die aktiven Einträge entscheidet zur Laufzeit
    // map_context_actions; Kopieren/Einfügen nutzen die Event-Zwischenablage.
    g.ctx_event = CreatePopupMenu();
    AppendMenuW(g.ctx_event, MF_STRING, ID_CTX_EDIT, L"Bearbeiten");
    AppendMenuW(g.ctx_event, MF_STRING, ID_CTX_COPY, L"Event kopieren");
    AppendMenuW(g.ctx_event, MF_STRING, ID_CTX_DEL, L"Löschen");
    AppendMenuW(g.ctx_event, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(g.ctx_event, MF_STRING, ID_CTX_NEW, L"Neues leeres Event hier");
    AppendMenuW(g.ctx_event, MF_STRING, ID_CTX_TEMPLATE_BASE + 0, L"Vorlage: Text-NPC");
    AppendMenuW(g.ctx_event, MF_STRING, ID_CTX_TEMPLATE_BASE + 1, L"Vorlage: Truhe (Item + Self-Switch)");
    AppendMenuW(g.ctx_event, MF_STRING, ID_CTX_TEMPLATE_BASE + 2, L"Vorlage: Tür (Self-Switch)");
    AppendMenuW(g.ctx_event, MF_STRING, ID_CTX_TEMPLATE_BASE + 3, L"Vorlage: Schalter (Self-Switch)");
    AppendMenuW(g.ctx_event, MF_STRING, ID_CTX_PASTE, L"Event hier einfügen");
    AppendMenuW(g.ctx_event, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(g.ctx_event, MF_STRING, ID_CTX_PLAYER_START, L"Spieler-Startposition hier setzen");

    // Hauptfenster
    WNDCLASSW wc{};
    wc.lpfnWndProc = main_proc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"RuneEditorMain";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    // Fix Fullbild-Resize: Ohne Hintergrund-Pinsel löscht Windows den Fenster-
    // Hintergrund NIE - beim Maximieren/ Vergröessern neu aufgedeckte Stellen
    // (Ränder zwischen den Controls) blieben schwarz/altes Bild stehen, weil
    // kein Control sie bemalt. BTNFACE passt zu den Controls (wie in den
    // Dialog-Klassen des Editors).
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&wc);

    WNDCLASSW wcv{};
    wcv.style = CS_DBLCLKS;
    wcv.lpfnWndProc = view_proc;
    wcv.hInstance = hInst;
    wcv.lpszClassName = L"RuneEditorView";
    wcv.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wcv.hbrBackground = CreateSolidBrush(RGB(16, 24, 32));
    RegisterClassW(&wcv);

    const DWORD main_style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    RECT adj{ 0, 0, 1440, 880 };
    AdjustWindowRect(&adj, main_style, TRUE);
    g.main = CreateWindowExW(0, L"RuneEditorMain", L"RuneEditor",
                             main_style, CW_USEDEFAULT, CW_USEDEFAULT,
                             adj.right - adj.left, adj.bottom - adj.top,
                             nullptr, g.menu, hInst, nullptr);
    if (!g.main) return 1;
    main_set_dpi(GetDpiForWindow(g.main));

    // Startgröße in logischen Einheiten, aber niemals größer als die
    // Arbeitsfläche des Monitors, auf dem Windows das Fenster platziert hat.
    RECT frame{0, 0, main_layout_scale(1440, g.main_dpi), main_layout_scale(880, g.main_dpi)};
    if (!AdjustWindowRectExForDpi(&frame, main_style, TRUE, 0, g.main_dpi))
        AdjustWindowRectEx(&frame, main_style, TRUE, 0);
    RECT initial{};
    GetWindowRect(g.main, &initial);
    EventLayoutRect wanted{static_cast<int>(initial.left), static_cast<int>(initial.top),
        static_cast<int>(initial.left + frame.right - frame.left),
        static_cast<int>(initial.top + frame.bottom - frame.top)};
    EventLayoutRect work{};
    if (event_view_work_area(g.main, nullptr, work)) wanted = event_layout_fit(work, wanted);
    SetWindowPos(g.main, nullptr, wanted.left, wanted.top, wanted.right - wanted.left,
                 wanted.bottom - wanted.top, SWP_NOZORDER | SWP_NOACTIVATE);
    // B1: gespeicherter Platz schlägt die Startgröße, wenn er noch passt.
    settings_apply_window();

    // Etappe 18a: eigenes Fenster-Icon (Runenstein, prozedural gezeichnet).
    set_window_icons(g.main, draw_icon_editor);

    // Klassische Werkzeugleiste und scrollbare Palette oberhalb des Kartenbaums.
    create_toolbar(g.main);
    if (!g_toolbar || !main_panel_create(g.palette, g.main, IDC_PANEL_PALETTE, g.main_dpi,
                                         main_palette_min_height, palette_place)) {
        MessageBoxW(g.main, L"Die Werkzeugpalette konnte nicht geöffnet werden.",
                    L"RuneEditor", MB_OK | MB_ICONERROR);
        DestroyWindow(g.main);
        return 1;
    }
    const HWND palette = g.palette.window;
    // Etappe 38: die Werkzeug-Radios sind doppelt zur Toolbar (Etappe 37)
    // und deshalb entfernt. Die Materialliste heisst jetzt Objekt-Material;
    // Löschen/Duplizieren liegen im Rechtsklickmenü, nur Drehen bleibt sichtbar.
    make_control(L"Button", L"Objekt-Material", BS_GROUPBOX | WS_GROUP,
                 0, 0, 1, 1, IDC_GRP_PREFAB, palette);
    g.list_prefab = make_control(L"ListBox", nullptr,
                                 WS_VSCROLL | WS_BORDER | WS_TABSTOP | LBS_NOTIFY | LBS_HASSTRINGS,
                                 0, 0, 1, 1, IDC_PREFAB_LIST, palette);
    make_control(L"Button", L"Drehen (R)", BS_PUSHBUTTON | WS_GROUP | WS_TABSTOP,
                 0, 0, 1, 1, IDC_BTN_ROTATE, palette);
    // Etappe 32/38: Undo/Redo und Objektaktionen sind Toolbar bzw. Rechtsklick.
    g.palette.ready = true;

    // Der Kartenbaum bleibt ein direktes Hauptfensterkind; alle bestehenden
    // Auswahl-, Umbenennungs- und Speicherprüfungen bleiben dadurch bestehen.
    // Etappe 32: Keine „Neu“/„Eigenschaften“-Knöpfe mehr über dem Baum
    // (abgeschnitten, doppelt zu Toolbar/Menü). Wie im RPG Maker XP:
    // Rechtsklick auf den Baum (Kontextmenü) bzw. Doppelklick = Eigenschaften.
    make_control(L"Static", L"Karten  (Rechtsklick: Neu, Eigenschaften …)", 0, 0, 0, 1, 1, IDC_LBL_MAPS);
    g.map_tree = make_control(WC_TREEVIEWW, nullptr,
                              WS_BORDER | TVS_HASBUTTONS | TVS_HASLINES |
                              TVS_LINESATROOT | TVS_EDITLABELS |
                              TVS_SHOWSELALWAYS | WS_TABSTOP,
                              0, 0, 1, 1, IDC_MAPTREE);
    maptree_update_buttons();
    map_tree_set_dpi(g.main_dpi);

    // Auch der Inspektor scrollt bei sehr niedrigen Fenstern, statt Liste und
    // Eingabefelder übereinander oder außerhalb des Fensters zu platzieren.
    if (!main_panel_create(g.inspector, g.main, IDC_PANEL_INSPECTOR, g.main_dpi,
                           main_inspector_min_height, inspector_place)) {
        MessageBoxW(g.main, L"Der Objektinspektor konnte nicht geöffnet werden.",
                    L"RuneEditor", MB_OK | MB_ICONERROR);
        DestroyWindow(g.main);
        return 1;
    }
    const HWND inspector = g.inspector.window;
    make_control(L"Static", L"Objekte", 0, 0, 0, 1, 1, IDC_LBL_OBJECTS, inspector);
    g.list_objs = make_control(WC_LISTVIEWW, nullptr,
                               WS_BORDER | LVS_REPORT | LVS_SINGLESEL |
                               LVS_SHOWSELALWAYS | WS_TABSTOP,
                               0, 0, 1, 1, IDC_OBJ_LIST, inspector);
    ListView_SetExtendedListViewStyle(g.list_objs,
                                      LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES |
                                      LVS_EX_DOUBLEBUFFER);
    {
        struct { const wchar_t* titel; int breite; } cols[] = {
            { L"#", 32 }, { L"Objekt", 104 }, { L"Typ", 80 }, { L"X", 48 },
            { L"Z", 48 },  { L"Drehung", 52 }, { L"Material", 72 },
        };
        for (int c = 0; c < 7; ++c) {
            LVCOLUMNW lc{};
            lc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
            lc.fmt = LVCFMT_LEFT;
            lc.pszText = const_cast<wchar_t*>(cols[c].titel);
            lc.cx = main_layout_scale(cols[c].breite, g.main_dpi);
            ListView_InsertColumn(g.list_objs, c, &lc);
        }
    }
    object_list_set_dpi(g.main_dpi);

    // Etappe 38: Event-/NPC-Liste mit Zählern. Klick = Kamera dorthin,
    // Doppelklick = F6/F5. Die Zähler stehen in der Überschrift.
    make_control(L"Static", L"Events / NPCs", 0, 0, 0, 1, 1, IDC_LBL_MARKERS, inspector);
    g.list_markers = make_control(WC_LISTVIEWW, nullptr,
                                  WS_BORDER | LVS_REPORT | LVS_SINGLESEL |
                                  LVS_SHOWSELALWAYS | WS_TABSTOP,
                                  0, 0, 1, 1, IDC_MARKER_LIST, inspector);
    ListView_SetExtendedListViewStyle(g.list_markers,
                                      LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES |
                                      LVS_EX_DOUBLEBUFFER);
    {
        struct { const wchar_t* titel; int breite; } cols[] = {
            { L"Art", 44 }, { L"Name", 120 }, { L"X", 52 }, { L"Z", 52 },
        };
        for (int c = 0; c < 4; ++c) {
            LVCOLUMNW lc{};
            lc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
            lc.fmt = LVCFMT_LEFT;
            lc.pszText = const_cast<wchar_t*>(cols[c].titel);
            lc.cx = main_layout_scale(cols[c].breite, g.main_dpi);
            ListView_InsertColumn(g.list_markers, c, &lc);
        }
    }
    marker_list_set_dpi(g.main_dpi);
    make_control(L"Button", L"Eigenschaften", BS_GROUPBOX,
                 0, 0, 1, 1, IDC_GRP_PROPS, inspector);
    make_control(L"Static", L"X", 0, 0, 0, 1, 1, IDC_LBL_X, inspector);
    g.ed_x = make_control(L"Edit", nullptr, WS_BORDER | WS_TABSTOP | ES_RIGHT | ES_AUTOHSCROLL,
                          0, 0, 1, 1, IDC_ED_X, inspector);
    make_control(L"Static", L"Z", 0, 0, 0, 1, 1, IDC_LBL_Z, inspector);
    g.ed_z = make_control(L"Edit", nullptr, WS_BORDER | WS_TABSTOP | ES_RIGHT | ES_AUTOHSCROLL,
                          0, 0, 1, 1, IDC_ED_Z, inspector);
    make_control(L"Static", L"Drehung", 0, 0, 0, 1, 1, IDC_LBL_ROT, inspector);
    g.ed_rot = make_control(L"Edit", nullptr, WS_BORDER | WS_TABSTOP | ES_RIGHT | ES_AUTOHSCROLL,
                            0, 0, 1, 1, IDC_ED_ROT, inspector);
    make_control(L"Static", L"Material", 0, 0, 0, 1, 1, IDC_LBL_TEX, inspector);
    g.ed_tex = make_control(L"Edit", nullptr, WS_BORDER | WS_TABSTOP | ES_LEFT | ES_AUTOHSCROLL,
                            0, 0, 1, 1, IDC_ED_TEX, inspector);
    for (HWND field : {g.ed_x, g.ed_z, g.ed_rot, g.ed_tex})
        SendMessageW(field, EM_SETLIMITTEXT, 1000000, 0);
    make_control(L"Button", L"Übernehmen", BS_PUSHBUTTON | WS_TABSTOP,
                 0, 0, 1, 1, IDC_BTN_APPLY, inspector);
    make_control(L"Static", L"Objekt auswählen.", 0,
                 0, 0, 1, 1, IDC_LBL_PROPS_HINT, inspector);
    // Etappe 27b: keine eigenen Dialoge, nur Wegweiser auf F5/F6.
    make_control(L"Button", L"Objekte (F5)", BS_PUSHBUTTON | WS_TABSTOP,
                 0, 0, 1, 1, IDC_BTN_INSP_PLACEMENT, inspector);
    make_control(L"Button", L"Events (F6)", BS_PUSHBUTTON | WS_TABSTOP,
                 0, 0, 1, 1, IDC_BTN_INSP_EVENTS, inspector);
    g.inspector.ready = true;

    // Viewport + Statusleiste
    g.view = CreateWindowExW(WS_EX_CLIENTEDGE, L"RuneEditorView", nullptr,
                             WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                             0, 0, 1, 1, g.main,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_VIEWPORT)),
                             hInst, nullptr);
    g.status = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr,
                               WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                               0, 0, 0, 0, g.main,
                               reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_STATUSBAR)),
                               hInst, nullptr);
    if (!g.view || !g.status) {
        MessageBoxW(g.main, L"Die 3D-Arbeitsfläche konnte nicht geöffnet werden.",
                    L"RuneEditor", MB_OK | MB_ICONERROR);
        DestroyWindow(g.main);
        return 1;
    }
    apply_font(g.status);
    // Etappe 38: Fehlerindicator als letztes Hauptfensterkind, damit er über
    // der Toolbar liegt. Sichtbar nur bei Problemen (F10-Dialogquelle).
    g.btn_error = make_control(L"Button", L"!", BS_PUSHBUTTON | WS_TABSTOP,
                               0, 0, 1, 1, IDC_BTN_ERROR, g.main);
    ShowWindow(g.btn_error, SW_HIDE);
    SendMessageW(g.list_prefab, LB_SETITEMHEIGHT, 0, main_layout_scale(22, g.main_dpi));
    layout_children(false); // vor Renderer::init auf die echte Clientgröße setzen

    // Renderer auf den Viewport
    static gfx::Renderer renderer;
    static world::Terrain terrain;
    RECT vr;
    GetClientRect(g.view, &vr);
    if (!renderer.init(g.view, std::max(1, static_cast<int>(vr.right)),
                       std::max(1, static_cast<int>(vr.bottom)))) {
        core::log_error("Renderer konnte nicht initialisiert werden");
        MessageBoxW(g.main, L"3D-Renderer konnte nicht gestartet werden.",
                    L"RuneEditor", MB_OK | MB_ICONERROR);
        return 1;
    }
    g.renderer = &renderer;
    g.terrain = &terrain;
    rune::app().renderer = &renderer;
    rune::app().terrain = &terrain;
    renderer.set_sky(0x3D6FB5, 0xBFD8EC);
    renderer.set_sun(math::Vec3{ -0.55f, 0.75f, 0.25f }, 0.35f);

    // Etappe 17h: Sound-Engine für den Sound-Test-Dialog (waveOut).
    if (!core::sound::init()) {
        core::log_warn("Starte ohne Sound weiter (Sound-Test deaktiviert)");
    }

    // Texturen: einmalig per eingebettetem Ruby erzeugen (game/editor/boot.rb).
    if (!rune::ruby::init(0, nullptr, g.root)) {
        core::log_warn("Ruby nicht gestartet - Editor läuft mit untexturierten Objekten");
        MessageBoxW(g.main, L"Die Ruby-Laufzeit konnte nicht gestartet werden. "
                            L"Der Editor läuft ohne Ruby-Texturen und Sounds weiter.\n\n"
                            L"Bitte log\\editor.log prüfen und den vollständigen Build erneut "
                            L"erstellen oder entpacken.",
                    L"RuneEditor: Ruby-Start", MB_OK | MB_ICONWARNING);
    } else if (!rune::ruby::load_script("game\\editor\\boot.rb")) {
        core::log_error("Editor-Texturen und Sounds konnten nicht vollständig registriert werden");
        MessageBoxW(g.main, L"Die Ruby-Skripte für Editor-Texturen und Sounds konnten nicht "
                            L"vollständig geladen werden. Der Editor läuft ohne diese Inhalte weiter.\n\n"
                            L"Bitte log\\editor.log prüfen und sicherstellen, dass die zur EXE "
                            L"gehörige Standardbibliothek neben ihr unter lib\\ruby vorhanden ist.",
                    L"RuneEditor: Ruby-Start", MB_OK | MB_ICONWARNING);
    }
    load_prefabs();
    renderer.set_terrain_tex(renderer.texture_index("gras"));

    // Projekt + Karten (Etappe 18b: Auswahl statt festes "dorf").
    {
        std::string startup = "dorf";
        if (!cli_project.empty()) {
            startup = cli_project;   // explizite Vorgabe gewinnt
        } else {
            std::string last;
            if (read_file(g.root + "\\log\\last_project.txt", last)) {
                // Zeilenumbrüche abschneiden
                while (!last.empty() && (last.back() == '\r' || last.back() == '\n')) {
                    last.pop_back();
                }
                std::wstring checked;
                if (!last.empty() && core::win_path::to_wide(last, checked)) startup = last;
                else if (!last.empty())
                    core::log_warn("Alter Projektmerker ist kein UTF-8; Projekt erneut auswählen");
            } else if (!g.settings.last_project.empty()) {
                // B9: neuer Merker in editor_settings.json (alter log-Merker fehlt).
                startup = rune::editor::editor_settings_project_name(g.settings.last_project);
            }
        }
        if (!switch_project(startup)) {
            // Rückfall: dorf, sonst erstes gefundenes Projekt.
            if (startup != "dorf" && switch_project("dorf")) {
                core::log_warn("Projekt '" + startup + "' fehlt, zurück auf 'dorf'");
            } else if (g.project_dir.empty()) {
                const std::vector<std::string> all = scan_projects();
                if (!all.empty()) switch_project(all.front());
            }
        }
    }

    // Prefab-Liste füllen (Etappe 37: gemeinsam mit „Neuer Typ“)
    refresh_prefab_list();
    // B9: gemerktes Werkzeug statt immer "Setzen". Der Weg über WM_COMMAND ist
    // derselbe wie ein Klick auf den Toolbar-Knopf - Statuszeile, Pinseltextur
    // und Ebenenwahl bleiben dadurch identisch.
    {
        const int tool_ids[6] = { 0, IDC_BTN_PLACE, IDC_BTN_SELECT, IDC_BTN_MOVE,
                                  IDC_BTN_PAINT, IDC_BTN_HEIGHT };
        const int tool = std::clamp(g.settings.tool, 1, 5);
        SendMessageW(g.main, WM_COMMAND, static_cast<WPARAM>(tool_ids[tool]), 0);
        if (tool == 2) {
            // Auswahl ist neutral und verlässt die Ebene nicht: gemerkte Ebene
            // wiederherstellen, damit der Neustart mitten im Eventbau weitergeht.
            g.layer = static_cast<EditorLayer>(std::clamp(g.settings.layer, 0, 2));
            if (g.menu_layer)
                CheckMenuRadioItem(g.menu_layer, ID_MENU_LAYER_TERRAIN, ID_MENU_LAYER_EVENTS,
                                   ID_MENU_LAYER_TERRAIN + static_cast<int>(g.layer), MF_BYCOMMAND);
            toolbar_sync_layer();
        }
    }
    sync_object_list();
    sync_property_fields();
    update_title();

    // Etappe 18a: Drag&Drop von PNG/BMP erlauben (Import als Textur).
    DragAcceptFiles(g.main, TRUE);

    // B9: Tooltips an Palette, Inspektor und Kartenbaum (die Werkzeugleiste
    // bringt ihre Texte selbst mit).
    tooltip_attach(g.main);
    ShowWindow(g.main, SW_SHOWDEFAULT);
    UpdateWindow(g.main);
    core::log_info("Editor-Hauptschleife läuft");
    // B9: Ein neuer Nutzer bekommt die vier ersten Schritte gezeigt - nur
    // solange etwas offen ist und er es nicht abgestellt hat.
    first_run_auto_open();

    // ------------------------------------------------------ Hauptschleife
    double last = qpc_now();
    double fps_accum = 0.0;
    int fps_frames = 0;
    bool running = true;
    while (running) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { running = false; break; }
            // Auch moduslose Dialoge brauchen Tab/Esc/Enter; Mehrzeiler
            // behalten Enter dank ES_WANTRETURN als Zeilenumbruch.
            if (g.props_dlg && IsDialogMessageW(g.props_dlg, &msg)) {
                // B5: Fokus im Scrollausschnitt nachführen (F2 / Neue Karte).
                event_view_reveal_new_focus(g_dlg_view, g.props_dlg);
                continue;
            }
            if (event_editor_open() && IsDialogMessageW(g_ev.win, &msg)) {
                event_view_reveal_new_focus(g_ev.view, g_ev.win);
                continue;
            }
            // B9: Strg+Z/Y in der Datenbank. WM_KEYDOWN geht an das fokussierte
            // Control, nicht an den Dialog - darum steht es hier in der
            // Schleife (wie Strg+S im Script-Editor). In Eingabefeldern bleibt
            // das native Undo des Controls zuständig.
            if (g_db.win && !g.data_prompt_active && msg.message == WM_KEYDOWN &&
                (msg.wParam == 'Z' || msg.wParam == 'Y') &&
                (GetKeyState(VK_CONTROL) & 0x8000) &&
                (msg.hwnd == g_db.win || IsChild(g_db.win, msg.hwnd))) {
                bool im_text = msg.hwnd == g_db.big || msg.hwnd == g_db.ed_gold;
                for (int i = 0; !im_text && i < DB_MAX_ROWS; ++i)
                    if (msg.hwnd == g_db.ed[i] || msg.hwnd == g_db.cb[i]) im_text = true;
                if (!im_text && !g_db.syncing) {
                    if (msg.wParam == 'Z') db_undo_action(); else db_redo_action();
                    continue;
                }
            }
            // B5/B9: Auch F9 bekommt Tabulator-Navigation und führt den Fokus
            // im Scrollausschnitt nach - sonst liegt das nächste Feld im Verborgenen.
            if (g_db.win && !g.data_prompt_active && IsDialogMessageW(g_db.win, &msg)) {
                event_view_reveal_new_focus(g_db.view, g_db.win);
                continue;
            }
            // B9: Hilfe und Verlauf sind moduslos, sollen sich aber wie
            // Dialoge bedienen lassen (Tabulator, Enter auf dem Knopf).
            if (g_help.win && !g.data_prompt_active &&
                (msg.hwnd == g_help.win || IsChild(g_help.win, msg.hwnd)) &&
                IsDialogMessageW(g_help.win, &msg)) continue;
            if (g_uh.win && !g.data_prompt_active &&
                (msg.hwnd == g_uh.win || IsChild(g_uh.win, msg.hwnd)) &&
                IsDialogMessageW(g_uh.win, &msg)) continue;
            if (g_clr.win && !g.data_prompt_active &&
                (msg.hwnd == g_clr.win || IsChild(g_clr.win, msg.hwnd)) &&
                IsDialogMessageW(g_clr.win, &msg)) continue;
            if (g_fr.win && !g.data_prompt_active &&
                (msg.hwnd == g_fr.win || IsChild(g_fr.win, msg.hwnd)) &&
                IsDialogMessageW(g_fr.win, &msg)) continue;
            // B5: F7 (Tileset) ebenso — Tabulator und Fokus-Nachführung im Ausschnitt.
            if (g_ts.win && !g.data_prompt_active && IsDialogMessageW(g_ts.win, &msg)) {
                event_view_reveal_new_focus(g_ts.view, g_ts.win);
                continue;
            }
            if (g_sc.win && (msg.hwnd == g_sc.win || IsChild(g_sc.win, msg.hwnd))) {
                // B9: Strg+Z/Y stellt Scriptlisten-Operationen zurück (Neu,
                // Löschen, Einfügen, Duplikat, Verschieben). Im Codefeld bleibt
                // das native Undo des Controls - Tippen ist kein Listen-Schritt.
                if (!g.data_prompt_active && msg.message == WM_KEYDOWN &&
                    (msg.wParam == 'Z' || msg.wParam == 'Y') &&
                    (GetKeyState(VK_CONTROL) & 0x8000) &&
                    msg.hwnd != g_sc.code && msg.hwnd != g_sc.name) {
                    if (msg.wParam == 'Z') sc_undo_action(); else sc_redo_action();
                    continue;
                }
                if (!g.data_prompt_active && msg.message == WM_KEYDOWN && msg.wParam == 'S' &&
                    (GetKeyState(VK_CONTROL) & 0x8000)) {
                    PostMessageW(g_sc.win, WM_COMMAND, MAKEWPARAM(IDSC_SAVE, BN_CLICKED), 0);
                    continue;
                }
                if (IsDialogMessageW(g_sc.win, &msg)) continue;
            }
            // B6: Trefferfenster der globalen Suche — Tabulator und Enter
            // (Springen) sollen wie in einem Dialog wirken.
            if (g_srch.win && (msg.hwnd == g_srch.win || IsChild(g_srch.win, msg.hwnd))) {
                if (!g.data_prompt_active && msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
                    DestroyWindow(g_srch.win);
                    continue;
                }
                if (IsDialogMessageW(g_srch.win, &msg)) continue;
            }
            const HWND old_focus = GetFocus();
            const bool main_child = msg.hwnd == g.main || IsChild(g.main, msg.hwnd);
            const int focused_id = old_focus ? GetDlgCtrlID(old_focus) : 0;
            const bool radio_arrow = focused_id == IDC_BTN_PLACE || focused_id == IDC_BTN_SELECT ||
                                     focused_id == IDC_BTN_MOVE || focused_id == IDC_BTN_PAINT ||
                                     focused_id == IDC_BTN_HEIGHT;
            const bool navigation = msg.message == WM_KEYDOWN &&
                (msg.wParam == VK_TAB || (radio_arrow &&
                 (msg.wParam == VK_UP || msg.wParam == VK_DOWN ||
                  msg.wParam == VK_LEFT || msg.wParam == VK_RIGHT)));
            if (!g.props_dlg && !g.data_prompt_active && main_child && navigation &&
                IsDialogMessageW(g.main, &msg)) {
                main_panel_reveal(g.palette, GetFocus());
                main_panel_reveal(g.inspector, GetFocus());
                continue;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (GetFocus() != old_focus) {
                main_panel_reveal(g.palette, GetFocus());
                main_panel_reveal(g.inspector, GetFocus());
            }
            if (event_editor_open()) event_view_reveal_new_focus(g_ev.view, g_ev.win);
            if (database_editor_open()) event_view_reveal_new_focus(g_db.view, g_db.win);
        }
        if (!running) break;

        const double now = qpc_now();
        float dt = static_cast<float>(now - last);
        last = now;
        if (dt > 0.1f) dt = 0.1f;
        if (dt < 0.0f) dt = 0.0f;

        update_camera(dt);
        handle_shortcuts();
        update_hover();
        render_frame();
        core::sound::update();   // Etappe 17h: Puffer des Sound-Tests füllen

        fps_accum += dt;
        ++fps_frames;
        if (fps_accum >= 0.5) {
            g.fps = static_cast<float>(fps_frames / fps_accum);
            fps_accum = 0.0;
            fps_frames = 0;
            update_status();
        }
    }

    rune::ruby::shutdown();
    renderer.shutdown();
    core::sound::shutdown();
    core::log_info("RuneEditor beendet");
    return 0;
}
