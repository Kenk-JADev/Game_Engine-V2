#pragma once
// ============================================================================
//  B6: Fehlerzeile finden — aus der Syntaxprüfung und aus dem Backtrace.
//
//  Die Engine meldet Fehler im Fenster „Rune3D - Script-Fehler“ (scripts.rb,
//  error_report). Dessen Text kann man kopieren und im Editor einfügen; diese
//  Datei liest daraus Script und Zeile. Verstanden werden:
//
//    Script 'Name' Zeile 12: RuntimeError ist aufgetreten.   (Kopfzeile)
//    Script 'Name':12:in 'update'                          (Backtrace)
//    Section007:12:in 'update'                             (roher Backtrace)
//    F11:3: syntax error, ...                              (Syntaxprüfung)
//    12                                                    (nur Zeilennummer)
//
//  Section### zählt nur die automatisch laufenden Scripts (autoload, XP 89
//  läuft als Fiber und fehlt) — dieselbe Regel wie Scripts.load_project.
//
//  Diese Datei verändert nichts und führt nichts aus.
// ============================================================================

#include "editor/json.h"
#include "editor/script_document.h"

#include <cstddef>
#include <string>
#include <vector>

namespace rune::editor {

enum class ScriptErrorSource { None, Current, Name, Section };

struct ScriptErrorLocation {
    bool ok = false;
    int line = 0;                  // 1-basiert
    std::string name;              // bei Name
    int section = -1;              // bei Section
    ScriptErrorSource source = ScriptErrorSource::None;
};

// Führt Ziffern ab `at` in eine Zahl; ohne Ziffern false. Überlange Zahlen
// werden abgelehnt statt überzulaufen.
inline bool script_error_number(const std::string& text, std::size_t at, int& out, std::size_t& next) {
    if (at >= text.size() || text[at] < '0' || text[at] > '9') return false;
    long long value = 0;
    std::size_t i = at;
    while (i < text.size() && text[i] >= '0' && text[i] <= '9') {
        value = value * 10 + (text[i] - '0');
        if (value > 1000000000LL) return false;
        ++i;
    }
    out = static_cast<int>(value);
    next = i;
    return true;
}

// Ruby: h['xp_default'].to_s.to_i — führende Ganzzahl, sonst 0.
inline int script_error_xp_number(const JsonValue& value) {
    std::string text;
    if (value.is_str()) text = value.str;
    else if (value.is_num()) return static_cast<int>(value.number());
    else return 0;
    std::size_t i = 0;
    while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) ++i;
    const bool negative = i < text.size() && text[i] == '-';
    if (negative || (i < text.size() && text[i] == '+')) ++i;
    long long parsed = 0;
    bool any = false;
    while (i < text.size() && text[i] >= '0' && text[i] <= '9') {
        parsed = parsed * 10 + (text[i] - '0');
        if (parsed > 1000000000LL) break;
        any = true;
        ++i;
    }
    if (!any) return 0;
    return static_cast<int>(negative ? -parsed : parsed);
}

inline std::string script_error_trim(const std::string& text) {
    std::size_t a = 0, b = text.size();
    while (a < b && (text[a] == ' ' || text[a] == '\t' || text[a] == '\r')) ++a;
    while (b > a && (text[b - 1] == ' ' || text[b - 1] == '\t' || text[b - 1] == '\r')) --b;
    return text.substr(a, b - a);
}

// Eine Zeile auswerten. Namen werden bis zum nächsten Apostroph gelesen —
// ein Apostroph im Scriptnamen selbst ist damit nicht darstellbar.
inline ScriptErrorLocation script_error_parse_line(const std::string& line) {
    ScriptErrorLocation loc;
    int number = 0;
    std::size_t next = 0;

    const std::size_t marker = line.find("Script '");
    if (marker != std::string::npos) {
        const std::size_t open = marker + 8;
        const std::size_t close = line.find('\'', open);
        if (close != std::string::npos) {
            const std::size_t after = close + 1;
            if (after < line.size() && line[after] == ':' &&
                script_error_number(line, after + 1, number, next)) {
                loc.ok = true; loc.line = number; loc.name = line.substr(open, close - open);
                loc.source = ScriptErrorSource::Name;
                return loc;
            }
            const std::string zeile = " Zeile ";
            if (line.compare(after, zeile.size(), zeile) == 0 &&
                script_error_number(line, after + zeile.size(), number, next)) {
                loc.ok = true; loc.line = number; loc.name = line.substr(open, close - open);
                loc.source = ScriptErrorSource::Name;
                return loc;
            }
        }
    }
    const std::size_t section = line.find("Section");
    if (section != std::string::npos &&
        script_error_number(line, section + 7, number, next) &&
        next < line.size() && line[next] == ':') {
        int zeile = 0;
        if (script_error_number(line, next + 1, zeile, next)) {
            loc.ok = true; loc.line = zeile; loc.section = number;
            loc.source = ScriptErrorSource::Section;
            return loc;
        }
    }
    const std::size_t editor = line.find("F11:");
    if (editor != std::string::npos && script_error_number(line, editor + 4, number, next)) {
        loc.ok = true; loc.line = number; loc.source = ScriptErrorSource::Current;
        return loc;
    }
    const std::string trimmed = script_error_trim(line);
    if (!trimmed.empty() && script_error_number(trimmed, 0, number, next) && next == trimmed.size()) {
        loc.ok = true; loc.line = number; loc.source = ScriptErrorSource::Current;
        return loc;
    }
    return loc;
}

// Erste brauchbare Angabe im ganzen Text. Die Kopfzeile von error_report steht
// vor dem Backtrace und wird darum zuerst gefunden.
inline ScriptErrorLocation script_error_parse(const std::string& text) {
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = text.find('\n', start);
        const std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        const ScriptErrorLocation loc = script_error_parse_line(line);
        if (loc.ok && loc.line > 0) return loc;
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return ScriptErrorLocation{};
}

// B8 Backtrace-Fenster: Methodenname aus „in 'update'“ bzw. „in `update'“
// (Ruby-Backtrace öffnet mit ' oder `, schliesst immer mit '). Leer, wenn die
// Zeile keine Methode nennt.
inline std::string script_error_method(const std::string& line) {
    const std::size_t in = line.find("in ");
    if (in == std::string::npos) return "";
    std::size_t open = in + 3;
    while (open < line.size() && line[open] == ' ') ++open;
    if (open >= line.size()) return "";
    const char q = line[open];
    if (q != '\'' && q != '`') return "";
    const std::size_t close = line.find('\'', open + 1);
    if (close == std::string::npos || close == open + 1) return "";
    return line.substr(open + 1, close - open - 1);
}

// B8 Backtrace-Fenster: ein Frame je brauchbarer Zeile, in Eingangsreihenfolge.
// Die Kopfzeile der Meldung (Script/Zeile) steht meist zuerst, danach die
// Aufrufstack-Frames. Anders als script_error_parse (nur die erste Angabe)
// liefert das alle Frames, damit ein Fenster sie auflisten und per Klick
// anspringen kann.
struct ScriptBacktraceFrame {
    ScriptErrorLocation loc;
    std::string method;          // leer, wenn die Zeile keine Methode nennt
};

inline std::vector<ScriptBacktraceFrame> script_error_parse_backtrace(const std::string& text) {
    std::vector<ScriptBacktraceFrame> frames;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = text.find('\n', start);
        const std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        const ScriptErrorLocation loc = script_error_parse_line(line);
        if (loc.ok && loc.line > 0) {
            ScriptBacktraceFrame frame;
            frame.loc = loc;
            frame.method = script_error_method(line);
            frames.push_back(frame);
        }
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return frames;
}

// Nur die Editor-Form „F11:Zeile“. Die Syntaxprüfung vergibt diesen Dateinamen
// selbst; geprüfter Code kann selbst „Script 'x':1“ enthalten und darf die
// gemeldete Zeile nicht verfälschen.
inline ScriptErrorLocation script_error_parse_syntax(const std::string& text) {
    std::size_t at = 0;
    while ((at = text.find("F11:", at)) != std::string::npos) {
        int number = 0;
        std::size_t next = 0;
        if (script_error_number(text, at + 4, number, next) && number > 0) {
            ScriptErrorLocation loc;
            loc.ok = true; loc.line = number; loc.source = ScriptErrorSource::Current;
            return loc;
        }
        at += 4;
    }
    return ScriptErrorLocation{};
}

// Section### -> Index in der Scriptliste. Gezählt wird wie in load_project:
// nur Einträge mit Namen und autoload = true, XP 89 ausgenommen.
inline int script_error_section_index(const JsonValue& root, int section) {
    const JsonValue* list = script_document_list(root);
    if (!list || section < 0) return -1;
    int running = 0;
    for (std::size_t i = 0; i < list->arr.size(); ++i) {
        const JsonValue& item = list->arr[i];
        if (!item.is_obj()) continue;
        const JsonValue* name = item.find("name");
        if (!name || !name->is_str() || name->str.empty()) continue;
        const JsonValue* autoload = item.find("autoload");
        if (!autoload || autoload->type != JsonValue::Type::Bool || !autoload->b) continue;
        const JsonValue* xp = item.find("xp_default");
        if (xp && script_error_xp_number(*xp) == 89) continue;
        if (running == section) return static_cast<int>(i);
        ++running;
    }
    return -1;
}

// Ziel-Index bestimmen; -1 wenn sich die Angabe nicht auflösen lässt.
inline int script_error_resolve(const JsonValue& root, const ScriptErrorLocation& loc, int current) {
    if (!loc.ok) return -1;
    const JsonValue* list = script_document_list(root);
    if (!list) return -1;
    const auto valid = [&](int index) {
        return index >= 0 && static_cast<std::size_t>(index) < list->arr.size() ? index : -1;
    };
    if (loc.source == ScriptErrorSource::Current) return valid(current);
    if (loc.source == ScriptErrorSource::Section) return valid(script_error_section_index(root, loc.section));
    if (loc.source == ScriptErrorSource::Name) {
        for (std::size_t i = 0; i < list->arr.size(); ++i) {
            const ScriptForm form = script_form_read(list->arr[i]);
            if (!form.name.empty() && form.name == loc.name) return static_cast<int>(i);
        }
    }
    return -1;
}

// Zeilenanfang und Zeilenende (ohne Zeilenende) einer 1-basierten Zeile.
// false, wenn es die Zeile nicht gibt — dann wird auch nicht gesprungen.
inline bool script_error_line_span(const std::string& code, int line,
                                   std::size_t& begin, std::size_t& end) {
    if (line < 1) return false;
    std::size_t at = 0;
    for (int i = 1; i < line; ++i) {
        const std::size_t next = code.find('\n', at);
        if (next == std::string::npos) return false;
        at = next + 1;
    }
    const std::size_t newline = code.find('\n', at);
    begin = at;
    end = newline == std::string::npos ? code.size() : newline;
    if (end > begin && code[end - 1] == '\r') --end;
    return true;
}

} // namespace rune::editor
