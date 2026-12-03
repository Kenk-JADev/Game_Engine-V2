#pragma once
// ============================================================================
//  B9: Editor-Farben (Ansicht -> "Farben...").
//
//  Die Marker der 3D-Ansicht hatten feste Farben im Code: NPC braun, Event
//  violett, Auswahl gelb, Blockzonen rot. Wer sie nicht unterscheiden kann
//  (Farbsinn, heller Bildschirm, eigener Geschmack), konnte nichts ändern.
//
//  Dieser Kern ist die EINE Quelle: Namen, Standardwerte, Hex-Text und JSON.
//  Die Standardwerte sind bewusst genau die bisherigen Konstanten - ohne
//  gespeicherte Änderung sieht der Editor also unverändert aus. Der Test
//  hält das fest (tools/editor_colors_test.cpp).
//
//  Gespeichert wird in editor_settings.json unter "colors", und zwar nur
//  geänderte Felder: eine alte Datei bleibt bytegleich.
// ============================================================================

#include <cstdint>
#include <string>
#include <vector>

#include "editor/json.h"

namespace rune::editor {

enum EditorColorSlot {
    EditorColorNpc = 0,
    EditorColorNpcPath,
    EditorColorSignPost,
    EditorColorSignBoard,
    EditorColorEvent,
    EditorColorSelection,
    EditorColorProjectStart,
    EditorColorPlacePreview,
    EditorColorBrushPaint,
    EditorColorBrushErase,
    EditorColorBrushHeight,
    EditorColorBrushSink,
    EditorColorBlocked,
    EditorColorGrid,
    EDITOR_COLOR_COUNT
};

struct EditorColorSpec {
    const char* key;      // Schlüssel in editor_settings.json
    const char* label;    // Anzeige im Dialog
    std::uint32_t def;    // Standard = bisherige Konstante im Code (0xRRGGBB)
};

inline const EditorColorSpec* editor_color_specs() {
    static const EditorColorSpec werte[EDITOR_COLOR_COUNT] = {
        {"npc",           "NPC (Figur)",              0xC49A6C},
        {"npc_path",      "NPC-Laufweg",              0x45B7F3},
        {"sign_post",     "Schild: Pfosten",          0x76502F},
        {"sign_board",    "Schild: Tafel",            0xD5AB69},
        {"event",         "Eventpunkt",               0xA96BE0},
        {"selection",     "Auswahlring",              0xFFE066},
        {"project_start", "Spielerstart (Projekt)",   0x38E0A0},
        {"place_preview", "Setz-Vorschau",            0xFFE27A},
        {"brush_paint",   "Bodenpinsel",              0x66CCFF},
        {"brush_erase",   "Radierer",                 0xFF6060},
        {"brush_height",  "Höhenpinsel (Berg)",       0xFF8830},
        {"brush_sink",    "Höhenpinsel (Senke)",      0x4FA3FF},
        {"blocked",       "Blockzone",                0xFF5A5A},
        {"grid",          "Raster um den Cursor",     0x9FB3C8},
    };
    return werte;
}

struct EditorColors {
    std::uint32_t value[EDITOR_COLOR_COUNT] = {};

    EditorColors() {
        const EditorColorSpec* specs = editor_color_specs();
        for (int i = 0; i < EDITOR_COLOR_COUNT; ++i) value[i] = specs[i].def;
    }

    bool changed() const {
        const EditorColorSpec* specs = editor_color_specs();
        for (int i = 0; i < EDITOR_COLOR_COUNT; ++i)
            if (value[i] != specs[i].def) return true;
        return false;
    }
};

inline bool editor_color_slot_valid(int slot) {
    return slot >= 0 && slot < EDITOR_COLOR_COUNT;
}

// "#RRGGBB", "RRGGBB", "#rgb" wird NICHT akzeptiert (mehrdeutig). Führende und
// abschließende Leerzeichen sind erlaubt, weil Menschen sie eintippen.
inline bool editor_color_parse_hex(const std::string& text, std::uint32_t& out) {
    std::size_t von = 0, bis = text.size();
    while (von < bis && (text[von] == ' ' || text[von] == '\t')) ++von;
    while (bis > von && (text[bis - 1] == ' ' || text[bis - 1] == '\t' ||
                         text[bis - 1] == '\r' || text[bis - 1] == '\n')) --bis;
    if (von < bis && text[von] == '#') ++von;
    if (bis - von != 6) return false;
    std::uint32_t wert = 0;
    for (std::size_t i = von; i < bis; ++i) {
        const char c = text[i];
        std::uint32_t ziffer = 0;
        if (c >= '0' && c <= '9') ziffer = static_cast<std::uint32_t>(c - '0');
        else if (c >= 'a' && c <= 'f') ziffer = static_cast<std::uint32_t>(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') ziffer = static_cast<std::uint32_t>(c - 'A' + 10);
        else return false;
        wert = (wert << 4) | ziffer;
    }
    out = wert;
    return true;
}

inline std::string editor_color_hex(std::uint32_t color) {
    static const char* ziffern = "0123456789ABCDEF";
    std::string text = "#";
    for (int shift = 20; shift >= 0; shift -= 4)
        text += ziffern[(color >> shift) & 0xFu];
    return text;
}

// Win32 COLORREF ist 0x00BBGGRR - die Umkehrung gehört hierher, damit sie
// geprüft ist und nicht an jeder Aufrufstelle neu erfunden wird.
inline std::uint32_t editor_color_bgr(std::uint32_t color) {
    return ((color & 0xFFu) << 16) | (color & 0xFF00u) | ((color >> 16) & 0xFFu);
}

inline std::uint32_t editor_color_from_bgr(std::uint32_t bgr) {
    return editor_color_bgr(bgr);   // dieselbe Vertauschung, zweimal = Identität
}

// Nur geänderte Felder schreiben: eine unveränderte Palette hinterlässt
// überhaupt keinen Schlüssel.
inline JsonValue editor_colors_to_json(const EditorColors& colors) {
    JsonValue root = JsonValue::make_obj();
    const EditorColorSpec* specs = editor_color_specs();
    for (int i = 0; i < EDITOR_COLOR_COUNT; ++i) {
        if (colors.value[i] == specs[i].def) continue;
        root.set(specs[i].key, JsonValue::make_str(editor_color_hex(colors.value[i])));
    }
    return root;
}

// Nachsichtig wie die übrigen Einstellungen: unbekannte Schlüssel bleiben
// erhalten, unbrauchbare Werte fallen auf den Standard zurück (kein Absturz,
// keine stille Ersatzfarbe, die anders aussieht als gespeichert).
inline EditorColors editor_colors_from_json(const JsonValue* root,
                                            std::vector<std::pair<std::string, JsonValue>>* extra = nullptr) {
    EditorColors colors;
    if (!root || !root->is_obj()) return colors;
    const EditorColorSpec* specs = editor_color_specs();
    for (const auto& paar : root->obj) {
        bool bekannt = false;
        for (int i = 0; i < EDITOR_COLOR_COUNT; ++i) {
            if (paar.first != specs[i].key) continue;
            bekannt = true;
            std::uint32_t wert = 0;
            if (paar.second.is_str() && editor_color_parse_hex(paar.second.str, wert))
                colors.value[i] = wert;
            else if (paar.second.is_num() && paar.second.number() >= 0.0 &&
                     paar.second.number() <= 16777215.0)
                colors.value[i] = static_cast<std::uint32_t>(paar.second.number());
            break;
        }
        if (!bekannt && extra) extra->push_back(paar);
    }
    return colors;
}

// Kurzfassung für Statuszeile und Fensterkopf.
inline std::string editor_colors_summary(const EditorColors& colors) {
    int geaendert = 0;
    const EditorColorSpec* specs = editor_color_specs();
    for (int i = 0; i < EDITOR_COLOR_COUNT; ++i)
        if (colors.value[i] != specs[i].def) ++geaendert;
    if (geaendert == 0) return "Standardfarben";
    return std::to_string(geaendert) + " von " + std::to_string(EDITOR_COLOR_COUNT) +
           " Farben geändert";
}

} // namespace rune::editor
