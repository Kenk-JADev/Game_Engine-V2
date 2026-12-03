#pragma once
// ============================================================================
//  B6: Syntaxfarben für den RGSS-Script-Editor (F11).
//
//  Der Tokenizer ist bewusst OHNE Win32, damit er kopflos geprüft werden kann
//  (tools/json_test.cpp). Er liefert nur Bereiche (Start, Länge, Art) — das
//  Einfärben übernimmt die Oberfläche. Nichts am Text wird verändert.
//
//  Abgedeckt: Kommentare (# und =begin/=end), Strings ("..." und '...'),
//  Zahlen (inkl. 0x, Unterstriche, Kommazahlen, Exponent), Symbole (:name),
//  Schlüsselwörter, Konstanten (grosser Anfangsbuchstabe), globale ($game_*)
//  und Instanz-/Klassenvariablen (@name, @@name).
//
//  Bewusste Grenzen (kein Ruby-Parser, nur eine Färbung):
//    - Regex-Literale (/.../) werden nicht erkannt: `/` ist mehrdeutig (Division).
//    - Heredocs und %w[]/%q[] bleiben ungefärbt.
//    - Interpolation #{...} wird als Teil des Strings gefärbt, nicht zerlegt.
//  Eine Färbung darf den Code nie verändern — sie ist rein darstellend.
// ============================================================================

#include <cctype>
#include <cstddef>
#include <string>
#include <vector>

namespace rune::editor {

enum class ScriptTokenKind {
    Plain, Keyword, Comment, String, Number, Symbol, Constant, Global, Instance
};

struct ScriptToken {
    std::size_t start = 0;
    std::size_t length = 0;
    ScriptTokenKind kind = ScriptTokenKind::Plain;
};

// Schlüsselwörter von Ruby/RGSS, die der Editor hervorhebt. Dieselbe Liste
// dient auch der Vervollständigung (Strg+Leertaste), damit beide nie auseinanderlaufen.
inline const std::vector<std::string>& script_keywords() {
    static const std::vector<std::string> words = {
        "alias", "and", "begin", "break", "case", "class", "def", "defined?",
        "do", "else", "elsif", "end", "ensure", "false", "for", "if", "in",
        "module", "next", "nil", "not", "or", "redo", "rescue", "retry",
        "return", "self", "super", "then", "true", "undef", "unless", "until",
        "when", "while", "yield",
        // RGSS-/Kernel-Helfer, die wie Schlüsselwörter wirken.
        "require", "include", "extend", "attr_accessor", "attr_reader",
        "attr_writer", "raise", "loop", "proc", "lambda", "print", "puts", "p"
    };
    return words;
}

inline bool script_keyword(const std::string& word) {
    for (const std::string& w : script_keywords()) if (word == w) return true;
    return false;
}

inline bool script_ident_start(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}
inline bool script_ident_char(char c) {
    return script_ident_start(c) || (c >= '0' && c <= '9');
}
inline bool script_digit(char c) { return c >= '0' && c <= '9'; }
inline bool script_hex(char c) {
    return script_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

// Steht der Offset am Zeilenanfang (nur Leerzeichen/Tabulatoren davor)?
inline bool script_line_start(const std::string& s, std::size_t i) {
    while (i > 0) {
        const char c = s[i - 1];
        if (c == '\n') return true;
        if (c != ' ' && c != '\t' && c != '\r') return false;
        --i;
    }
    return true;
}

// Einzelner Durchlauf, O(n). Bereiche überlappen nie und liegen in Ordnung.
inline std::vector<ScriptToken> script_tokenize(const std::string& code) {
    std::vector<ScriptToken> out;
    const std::size_t n = code.size();
    std::size_t i = 0;
    const auto push = [&](std::size_t start, std::size_t end, ScriptTokenKind k) {
        if (end > start) out.push_back({ start, end - start, k });
    };
    while (i < n) {
        const char c = code[i];

        // Blockkommentar =begin ... =end (beide am Zeilenanfang).
        if (c == '=' && script_line_start(code, i) && code.compare(i, 6, "=begin") == 0 &&
            (i + 6 >= n || code[i + 6] == '\n' || code[i + 6] == '\r' ||
             code[i + 6] == ' ' || code[i + 6] == '\t')) {
            std::size_t j = i + 6;
            while (j < n) {
                if (code[j] == '\n') {
                    std::size_t k = j + 1;
                    if (code.compare(k, 4, "=end") == 0) {
                        k += 4;
                        while (k < n && code[k] != '\n') ++k;
                        j = k;
                        break;
                    }
                }
                ++j;
            }
            if (j > n) j = n;
            push(i, j, ScriptTokenKind::Comment);
            i = j;
            continue;
        }

        // Zeilenkommentar.
        if (c == '#') {
            std::size_t j = i;
            while (j < n && code[j] != '\n') ++j;
            push(i, j, ScriptTokenKind::Comment);
            i = j;
            continue;
        }

        // Strings. Ruby-Strings dürfen über Zeilen gehen.
        if (c == '"' || c == '\'') {
            const char quote = c;
            std::size_t j = i + 1;
            while (j < n) {
                if (code[j] == '\\' && j + 1 < n) { j += 2; continue; }
                if (code[j] == quote) { ++j; break; }
                ++j;
            }
            push(i, j, ScriptTokenKind::String);
            i = j;
            continue;
        }

        // Zahlen: 0x…, 1_000, 1.5, 2e3. Ein Punkt gehört nur dazu, wenn eine
        // Ziffer folgt — sonst ist es ein Methodenaufruf (1.times).
        if (script_digit(c)) {
            std::size_t j = i;
            if (c == '0' && i + 1 < n && (code[i + 1] == 'x' || code[i + 1] == 'X')) {
                j = i + 2;
                while (j < n && (script_hex(code[j]) || code[j] == '_')) ++j;
            } else {
                while (j < n && (script_digit(code[j]) || code[j] == '_')) ++j;
                if (j + 1 < n && code[j] == '.' && script_digit(code[j + 1])) {
                    ++j;
                    while (j < n && (script_digit(code[j]) || code[j] == '_')) ++j;
                }
                if (j < n && (code[j] == 'e' || code[j] == 'E')) {
                    std::size_t k = j + 1;
                    if (k < n && (code[k] == '+' || code[k] == '-')) ++k;
                    if (k < n && script_digit(code[k])) {
                        j = k;
                        while (j < n && script_digit(code[j])) ++j;
                    }
                }
            }
            push(i, j, ScriptTokenKind::Number);
            i = j;
            continue;
        }

        // Globale Variablen ($game_player, $data_actors).
        if (c == '$' && i + 1 < n && script_ident_start(code[i + 1])) {
            std::size_t j = i + 1;
            while (j < n && script_ident_char(code[j])) ++j;
            push(i, j, ScriptTokenKind::Global);
            i = j;
            continue;
        }

        // Instanz- und Klassenvariablen (@hp, @@count).
        if (c == '@' && i + 1 < n && (script_ident_start(code[i + 1]) || code[i + 1] == '@')) {
            std::size_t j = i + 1;
            if (code[j] == '@') ++j;
            if (j < n && script_ident_start(code[j])) {
                while (j < n && script_ident_char(code[j])) ++j;
                push(i, j, ScriptTokenKind::Instance);
                i = j;
                continue;
            }
        }

        // Symbole (:name). Kein :: (Scope) und kein Ternär-":" vor Leerzeichen.
        if (c == ':' && i + 1 < n && script_ident_start(code[i + 1]) &&
            (i == 0 || code[i - 1] != ':')) {
            std::size_t j = i + 1;
            while (j < n && script_ident_char(code[j])) ++j;
            push(i, j, ScriptTokenKind::Symbol);
            i = j;
            continue;
        }

        // Bezeichner: Schlüsselwort, Konstante oder schlicht.
        if (script_ident_start(c)) {
            std::size_t j = i;
            while (j < n && script_ident_char(code[j])) ++j;
            // Ruby erlaubt ? und ! am Methodennamen (defined?, empty?).
            if (j < n && (code[j] == '?' || code[j] == '!')) ++j;
            const std::string word = code.substr(i, j - i);
            ScriptTokenKind kind = ScriptTokenKind::Plain;
            if (script_keyword(word)) kind = ScriptTokenKind::Keyword;
            else if (c >= 'A' && c <= 'Z') kind = ScriptTokenKind::Constant;
            if (kind != ScriptTokenKind::Plain) push(i, j, kind);
            i = j;
            continue;
        }

        ++i;
    }
    return out;
}

// ---- Umsetzung nach UTF-16 -------------------------------------------------
// RichEdit zählt Positionen in UTF-16-Codeeinheiten, der Tokenizer in UTF-8-
// Bytes. Deutsche Kommentare (ä/ö/ü/ß) und Emoji verschieben sonst jede Farbe.
// Die Bereiche sind geordnet und überlappungsfrei, darum genügt EIN Durchlauf.

// Bytes und UTF-16-Einheiten des Zeichens an `w`; setzt `w` weiter.
// Bewusst std::u16string statt std::wstring: unter Windows ist wchar_t 16 Bit,
// unter Linux 32 Bit — nur u16string ist auf beiden Plattformen wirklich UTF-16.
inline std::size_t script_utf8_advance(const std::u16string& wide, std::size_t& w) {
    const unsigned int c = static_cast<char16_t>(wide[w]);
    if (c >= 0xD800u && c <= 0xDBFFu && w + 1 < wide.size()) {
        const unsigned int lo = static_cast<char16_t>(wide[w + 1]);
        if (lo >= 0xDC00u && lo <= 0xDFFFu) { w += 2; return 4; }
    }
    ++w;
    if (c < 0x80u) return 1;
    if (c < 0x800u) return 2;
    return 3;
}

inline std::vector<ScriptToken> script_tokens_utf16(const std::u16string& wide,
                                                    const std::vector<ScriptToken>& tokens) {
    std::vector<ScriptToken> out;
    std::size_t byte = 0, w = 0, ti = 0;
    const std::size_t n = wide.size();
    while (ti < tokens.size()) {
        while (w < n && byte < tokens[ti].start) byte += script_utf8_advance(wide, w);
        if (byte != tokens[ti].start) break;   // passt nicht zusammen: lieber ungefärbt
        const std::size_t start_w = w;
        const std::size_t target = tokens[ti].start + tokens[ti].length;
        while (w < n && byte < target) byte += script_utf8_advance(wide, w);
        if (byte != target) break;
        out.push_back({ start_w, w - start_w, tokens[ti].kind });
        ++ti;
    }
    return out;
}

// ---- Vervollständigung -----------------------------------------------------
// Strg+Leertaste im Codefeld: gemeinsamer Anfang aller passenden Begriffe.
// Ein eindeutiges Präfix wird zum vollen Wort ergänzt, bei mehreren Treffern
// nur bis zur gemeinsamen Stelle. Portabel und ohne Win32, damit kopflos
// geprüft werden kann, dass die Liste mit den Syntaxfarben übereinstimmt.
inline std::string script_complete(const std::string& prefix) {
    if (prefix.empty()) return {};
    std::string low;
    low.reserve(prefix.size());
    for (char c : prefix)
        low += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    std::string best;
    const auto apply = [&](const std::string& word) {
        if (word.size() < low.size()) return;
        for (std::size_t i = 0; i < low.size(); ++i) {
            const char w = static_cast<char>(std::tolower(static_cast<unsigned char>(word[i])));
            if (w != low[i]) return;
        }
        if (best.empty()) { best = word; return; }
        std::size_t shared = 0;
        while (shared < best.size() && shared < word.size() && best[shared] == word[shared])
            ++shared;
        best.resize(shared);
    };
    for (const std::string& word : script_keywords()) apply(word);

    // RGSS-Globalvariablen sind keine Ruby-Schlüsselwörter, aber häufige Ziele.
    static const char* const globals[] = {
        "$game_actors", "$game_battle", "$game_map", "$game_message",
        "$game_party", "$game_player", "$game_switches", "$game_system",
        "$game_temp", "$game_variables"
    };
    for (const char* word : globals) apply(word);
    return best;
}

// ---- Palette ---------------------------------------------------------------
// Ruhige Farben auf hellem Grund (der Editor nutzt die Systemfarbe BTNFACE).
struct ScriptColor { unsigned char r = 0, g = 0, b = 0; };

inline ScriptColor script_token_color(ScriptTokenKind kind) {
    switch (kind) {
        case ScriptTokenKind::Keyword:  return { 0, 0, 200 };
        case ScriptTokenKind::Comment:  return { 0, 120, 0 };
        case ScriptTokenKind::String:   return { 163, 21, 21 };
        case ScriptTokenKind::Number:   return { 9, 110, 140 };
        case ScriptTokenKind::Symbol:   return { 128, 0, 128 };
        case ScriptTokenKind::Constant: return { 30, 110, 150 };
        case ScriptTokenKind::Global:   return { 140, 70, 0 };
        case ScriptTokenKind::Instance: return { 130, 0, 80 };
        case ScriptTokenKind::Plain:    break;
    }
    return { 0, 0, 0 };
}

// COLORREF-Layout (0x00BBGGRR), ohne windows.h — die Oberfläche nutzt es direkt.
inline unsigned long script_colorref(ScriptTokenKind kind) {
    const ScriptColor c = script_token_color(kind);
    return static_cast<unsigned long>(c.r) |
           (static_cast<unsigned long>(c.g) << 8) |
           (static_cast<unsigned long>(c.b) << 16);
}

// Ab dieser Textgröße wird nicht mehr gefärbt: Einfärben kostet pro Zeichen,
// und ein 8-MB-Skript soll den Editor nicht blockieren. Normale RGSS-Skripte
// liegen deutlich darunter.
constexpr std::size_t SCRIPT_HIGHLIGHT_MAX = 256u * 1024u;

inline bool script_highlight_worthwhile(std::size_t bytes) {
    return bytes <= SCRIPT_HIGHLIGHT_MAX;
}

} // namespace rune::editor
