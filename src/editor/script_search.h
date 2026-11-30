#pragma once
// ============================================================================
//  B6: Suche über ALLE Projektscripts (F11) — portabel und kopflos prüfbar.
//
//  Durchsucht wird der Code, wie er in scripts.json steht (UTF-8, LF), nicht der
//  angezeigte Text. Die Trefferliste braucht dafür Zeile/Spalte und einen
//  lesbaren Ausschnitt; der Sprung in den Editor braucht zusätzlich die
//  Umsetzung der Byte-Position in die CRLF-Anzeige des Edit-Felds.
//
//  Groß-/Kleinschreibung wird wie bei der Suche im einzelnen Script (F3)
//  ignoriert, und zwar für ASCII — bewusst dieselbe Regel, damit F3 und die
//  globale Suche nie unterschiedliche Treffer liefern. Umlaute werden daher
//  nicht gefaltet ("Änderung" findet nicht "änderung").
//
//  Diese Datei verändert nichts: sie liefert nur Fundstellen.
// ============================================================================

#include "editor/json.h"
#include "editor/script_document.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace rune::editor {

// Mehr Treffer braucht keine Liste; darüber wird nur noch gezählt.
constexpr std::size_t SCRIPT_SEARCH_MAX_HITS = 2000;
// Länge des Ausschnitts in Bytes (Umlaute zählen also doppelt).
constexpr std::size_t SCRIPT_SEARCH_SNIPPET = 160;

struct ScriptSearchHit {
    std::size_t script = 0;    // Index in der Scriptliste
    std::size_t offset = 0;    // Byte-Offset im UTF-8-Code
    std::size_t length = 0;    // Länge des Treffers in Bytes
    int line = 1;              // 1-basiert
    int column = 1;            // 1-basiert, in UTF-16-Einheiten wie die Cursor-Anzeige
    std::string snippet;       // Trefferzeile, gekürzt und ohne Rand-Leerzeichen
};

struct ScriptSearchResult {
    std::vector<ScriptSearchHit> hits;
    std::size_t total = 0;      // alle Treffer, auch jenseits der Grenze
    std::size_t scripts = 0;    // durchsuchte Scripts
    bool truncated = false;
};

inline char script_search_fold(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

// Ein Zeichen ab `i` lesen und `i` weiterstellen. Ungültige Folgen werden als
// einzelnes Byte behandelt, damit die Suche nie in einer Endlosschleife hängt.
inline unsigned int script_search_decode(const std::string& text, std::size_t& i) {
    const unsigned char lead = static_cast<unsigned char>(text[i]);
    const auto continuation = [&](std::size_t k) {
        return i + k < text.size() &&
               (static_cast<unsigned char>(text[i + k]) & 0xC0u) == 0x80u;
    };
    const auto tail = [&](std::size_t k) {
        return static_cast<unsigned int>(static_cast<unsigned char>(text[i + k]) & 0x3Fu);
    };
    if (lead < 0x80u) { ++i; return lead; }
    if (lead >= 0xC2u && lead <= 0xDFu && continuation(1)) {
        const unsigned int cp = ((lead & 0x1Fu) << 6) | tail(1);
        i += 2; return cp;
    }
    if (lead >= 0xE0u && lead <= 0xEFu && continuation(1) && continuation(2)) {
        const unsigned int cp = ((lead & 0x0Fu) << 12) | (tail(1) << 6) | tail(2);
        i += 3; return cp;
    }
    if (lead >= 0xF0u && lead <= 0xF4u && continuation(1) && continuation(2) && continuation(3)) {
        const unsigned int cp = ((lead & 0x07u) << 18) | (tail(1) << 12) | (tail(2) << 6) | tail(3);
        i += 4; return cp;
    }
    ++i; return lead;
}

inline std::size_t script_search_width(unsigned int codepoint) {
    return codepoint > 0xFFFFu ? 2u : 1u;   // Surrogatpaar zählt zwei Einheiten
}

struct ScriptSearchPosition {
    int line = 1;
    int column = 1;
    std::size_t line_start = 0;
    std::size_t line_end = 0;   // ohne Zeilenende
};

// Zeile/Spalte einer Byte-Position. Die Spalte zählt UTF-16-Einheiten, damit sie
// mit der Anzeige „Zeile x · Spalte y“ unter dem Codefenster übereinstimmt.
inline ScriptSearchPosition script_search_position(const std::string& code, std::size_t offset) {
    ScriptSearchPosition pos;
    offset = std::min(offset, code.size());
    std::size_t i = 0, column = 0;
    while (i < offset) {
        const std::size_t before = i;
        const unsigned int cp = script_search_decode(code, i);
        if (i > offset) { i = before; break; }   // Position mitten im Zeichen
        if (cp == '\n') { ++pos.line; column = 0; pos.line_start = i; }
        else column += script_search_width(cp);
    }
    pos.column = static_cast<int>(column + 1);
    const std::size_t newline = code.find('\n', pos.line_start);
    pos.line_end = newline == std::string::npos ? code.size() : newline;
    if (pos.line_end > pos.line_start && code[pos.line_end - 1] == '\r') --pos.line_end;
    return pos;
}

// Trefferzeile als lesbare Ausschnitt: Rand-Leerzeichen weg, zu lange Zeilen
// rund um den Treffer gekürzt. Nie mitten in einem UTF-8-Zeichen schneiden.
inline std::string script_search_snippet(const std::string& code, const ScriptSearchPosition& pos,
                                         std::size_t offset, std::size_t limit = SCRIPT_SEARCH_SNIPPET) {
    std::size_t begin = pos.line_start, end = pos.line_end;
    while (begin < end && (code[begin] == ' ' || code[begin] == '\t')) ++begin;
    while (end > begin && (code[end - 1] == ' ' || code[end - 1] == '\t')) --end;
    if (limit == 0 || end - begin <= limit) return code.substr(begin, end - begin);

    const std::size_t match = offset >= begin ? offset - begin : 0;
    std::size_t cut = match > limit / 2 ? match - limit / 2 : 0;
    while (cut > 0 && (static_cast<unsigned char>(code[begin + cut]) & 0xC0u) == 0x80u) ++cut;
    std::size_t stop = std::min(end - begin, cut + limit);
    while (stop < end - begin && (static_cast<unsigned char>(code[begin + stop]) & 0xC0u) == 0x80u) ++stop;
    std::string out;
    if (cut > 0) out += "…";
    out += code.substr(begin + cut, stop - cut);
    if (stop < end - begin) out += "…";
    return out;
}

// Treffer in einem Codeblock. Nicht überlappend, aufsteigend — dieselbe Regel
// wie beim Ersetzen, damit die Zahl der Treffer zur Zahl der Ersetzungen passt.
inline void script_search_code(const std::string& code, const std::string& needle,
                               std::size_t script, ScriptSearchResult& out,
                               std::size_t limit = SCRIPT_SEARCH_MAX_HITS, bool match_case = false) {
    if (needle.empty() || needle.size() > code.size()) return;
    std::string folded = needle;
    if (!match_case) for (char& c : folded) c = script_search_fold(c);
    const std::size_t last = code.size() - needle.size();
    for (std::size_t i = 0; i <= last; ) {
        bool match = true;
        for (std::size_t k = 0; k < needle.size(); ++k) {
            const char c = match_case ? code[i + k] : script_search_fold(code[i + k]);
            if (c != folded[k]) { match = false; break; }
        }
        if (!match) { ++i; continue; }
        ++out.total;
        if (out.hits.size() < limit) {
            ScriptSearchHit hit;
            hit.script = script;
            hit.offset = i;
            hit.length = needle.size();
            const ScriptSearchPosition pos = script_search_position(code, i);
            hit.line = pos.line;
            hit.column = pos.column;
            hit.snippet = script_search_snippet(code, pos, i);
            out.hits.push_back(std::move(hit));
        } else out.truncated = true;
        i += needle.size();
    }
}

// Suche über die Scriptliste des Dokuments. Geschützte oder mehrdeutige
// Einträge werden mit durchsucht — Lesen ist immer erlaubt; der Sprung prüft
// separat, ob der Code überhaupt angezeigt werden kann.
inline ScriptSearchResult script_search_all(const JsonValue& root, const std::string& needle,
                                            std::size_t limit = SCRIPT_SEARCH_MAX_HITS,
                                            bool match_case = false) {
    ScriptSearchResult out;
    if (needle.empty()) return out;
    const JsonValue* list = script_document_list(root);
    if (!list) return out;
    for (std::size_t i = 0; i < list->arr.size(); ++i) {
        ++out.scripts;
        const ScriptForm form = script_form_read(list->arr[i]);
        script_search_code(form.code, needle, i, out, limit, match_case);
    }
    return out;
}

// Byte-Position im gespeicherten Code (UTF-8, LF) -> Position im Edit-Feld.
// Das Feld zeigt CRLF und zählt UTF-16-Einheiten; ohne diese Umsetzung landet
// der Sprung bei Umlauten oder ab der zweiten Zeile neben dem Treffer.
inline std::size_t script_display_offset(const std::string& code, std::size_t byte_offset) {
    const std::size_t stop = std::min(byte_offset, code.size());
    std::size_t i = 0, units = 0;
    while (i < stop) {
        const std::size_t before = i;
        const unsigned int cp = script_search_decode(code, i);
        if (i > stop) { i = before; break; }
        // Ein alleinstehendes LF wird in der Anzeige zu CRLF (sc_display_text).
        if (cp == '\n' && (before == 0 || code[before - 1] != '\r')) units += 2;
        else units += script_search_width(cp);
    }
    return units;
}

// Liegt der Treffer noch an seiner Stelle? Zwischen Suche und Sprung kann der
// Code bearbeitet worden sein — dann verschieben sich die Byte-Positionen.
// Statt neben den Treffer zu springen, wird der nächstliegende neu bestimmt.
inline bool script_search_relocate(const std::string& code, ScriptSearchHit& hit,
                                   const std::string& needle, bool match_case = false) {
    if (needle.empty()) return false;
    const auto equal = [&](std::size_t at) {
        if (at + needle.size() > code.size()) return false;
        for (std::size_t k = 0; k < needle.size(); ++k) {
            const char c = match_case ? code[at + k] : script_search_fold(code[at + k]);
            const char n = match_case ? needle[k] : script_search_fold(needle[k]);
            if (c != n) return false;
        }
        return true;
    };
    if (equal(hit.offset)) {
        const ScriptSearchPosition pos = script_search_position(code, hit.offset);
        hit.line = pos.line; hit.column = pos.column;
        hit.snippet = script_search_snippet(code, pos, hit.offset);
        hit.length = needle.size();
        return true;
    }
    ScriptSearchResult fresh;
    script_search_code(code, needle, hit.script, fresh, SCRIPT_SEARCH_MAX_HITS, match_case);
    if (fresh.hits.empty()) return false;
    std::size_t chosen = 0;
    for (std::size_t i = 0; i < fresh.hits.size(); ++i)
        if (fresh.hits[i].offset >= hit.offset) { chosen = i; break; }
    hit = fresh.hits[chosen];
    return true;
}

// Beschriftung einer Trefferzeile: „003 Scene_Map · Zeile 42 · def update“.
inline std::string script_search_label(const ScriptSearchHit& hit, const std::string& name) {
    std::string label = script_index_label(hit.script) + " " +
        (name.empty() ? std::string("[namenlos]") : name);
    label += "  ·  Zeile " + std::to_string(hit.line);
    if (!hit.snippet.empty()) label += "  ·  " + hit.snippet;
    return label;
}

} // namespace rune::editor
