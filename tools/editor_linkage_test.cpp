// ============================================================================
//  B9: Windows-Build-Wächter für den Editor (kopflos).
//
//  Anlass: zwei Fehler, die kein portabler Test und keine Win32-Attrappe sieht,
//  weil sie erst die ECHTE Übersetzungseinheit betreffen:
//
//    1. sc_snapshot/sc_push_undo wurden in script_dialog_win.h BENUTZT, bevor
//       sie deklariert waren (Definition stand 70 Zeilen tiefer). C++ verlangt
//       die Deklaration vor dem ersten Aufruf -> "not declared in this scope".
//    2. first_run_refresh war in editor_main.cpp nicht-statisch vorwärts-
//       deklariert und im Fenster-Header static definiert -> "was declared
//       'extern' and later 'static'".
//
//  Beides bricht nur den Windows-Build; die portablen Kerne bauen weiter. Dieser
//  Test liest darum editor_main.cpp SO WIE DER COMPILER: mit den eingebundenen
//  Repo-Headern in der richtigen Reihenfolge, und prüft zwei Regeln:
//
//    A) Jede freie Funktion ist deklariert oder definiert, bevor sie zum ersten
//       Mal aufgerufen wird.
//    B) Eine static-Definition folgt nie auf eine nicht-statische Deklaration.
//
//  Klassenmitglieder, Lambdas und Aufrufe über Objekt/Pfeil/Namensraum bleiben
//  außen vor - sie haben andere Regeln. Der Scanner prüft sich zuerst selbst.
//
//  Kopflos:
//    g++ -std=c++20 -O1 -Wall -Wextra -Werror -Wno-unused-parameter
//        -Isrc tools/editor_linkage_test.cpp -o editor_linkage_test
//    ./editor_linkage_test <Repo-Wurzel>
//  Exit-Code 0 = alles grün.
// ============================================================================

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

static int checks = 0, failures = 0;
static void check(const std::string& name, bool ok) {
    ++checks;
    if (!ok) ++failures;
    std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", name.c_str());
}

static bool read_text(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

static bool is_ident(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

// ---------------------------------------------------------------------------
//  Kommentare und Literale entfernen, Zeilenzahl erhalten. Include-Zeilen muss
//  man VORHER lesen: ein Streicher, der auch "editor/x.h" leerräumt, findet
//  keine Einbindungen mehr (genau daran ist der erste Entwurf gescheitert).
// ---------------------------------------------------------------------------
static std::string strip_code(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    std::size_t i = 0;
    while (i < raw.size()) {
        const char c = raw[i];
        const char n = i + 1 < raw.size() ? raw[i + 1] : '\0';
        if (c == '/' && n == '/') {
            while (i < raw.size() && raw[i] != '\n') { out += ' '; ++i; }
            continue;
        }
        if (c == '/' && n == '*') {
            out += "  ";
            i += 2;
            while (i < raw.size() && !(raw[i] == '*' && i + 1 < raw.size() && raw[i + 1] == '/')) {
                out += raw[i] == '\n' ? '\n' : ' ';
                ++i;
            }
            if (i < raw.size()) { out += "  "; i += 2; }
            continue;
        }
        // Roher Text: R"HELP( ... )HELP" (help_text.h benutzt das).
        if (c == 'R' && n == '"') {
            const std::size_t open = raw.find('(', i + 2);
            if (open != std::string::npos) {
                const std::string delim = raw.substr(i + 2, open - (i + 2));
                const std::string ende = ")" + delim + "\"";
                const std::size_t close = raw.find(ende, open + 1);
                if (close != std::string::npos) {
                    out += "\"\"";
                    for (std::size_t k = i; k < close + ende.size(); ++k)
                        if (raw[k] == '\n') out += '\n';
                    i = close + ende.size();
                    continue;
                }
            }
        }
        if (c == '"' || c == '\'') {
            const char quote = c;
            out += quote;
            out += quote;
            ++i;
            while (i < raw.size() && raw[i] != quote) {
                if (raw[i] == '\\' && i + 1 < raw.size()) { out += ' '; ++i; }
                if (raw[i] == '\n') out += '\n';
                else out += ' ';
                ++i;
            }
            if (i < raw.size()) ++i;
            continue;
        }
        out += c;
        ++i;
    }
    return out;
}

static std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> lines;
    std::string cur;
    for (char c : text) {
        if (c == '\n') { lines.push_back(cur); cur.clear(); }
        else cur += c;
    }
    lines.push_back(cur);
    return lines;
}

// ---------------------------------------------------------------------------
//  Übersetzungseinheit aufbauen: editor_main.cpp mit allen Repo-Headern, in
//  der Reihenfolge der Einbindung, jede Datei einmal (#pragma once).
// ---------------------------------------------------------------------------
struct TranslationUnit {
    std::string text;                       // eine Zeile je Eintrag, mit \n
    std::vector<std::string> file;          // Datei je Zeile
    std::vector<int> line;                  // Originalzeile je Zeile
    std::vector<std::size_t> offset;        // Textoffset je Zeile
    std::set<std::string> files;

    void build(const std::string& root) {
        seen.clear();
        expand(root, root + "/src/editor/editor_main.cpp", 0);
        std::string joined;
        for (std::size_t i = 0; i < file.size(); ++i) {
            offset.push_back(joined.size());
            joined += lines_cache[i];
            joined += '\n';
        }
        text = strip_preprocessor(joined);
    }

    std::string where(std::size_t pos) const {
        std::size_t idx = static_cast<std::size_t>(
            std::upper_bound(offset.begin(), offset.end(), pos) - offset.begin());
        if (idx > 0) --idx;
        if (idx >= file.size()) return "?";
        return file[idx] + ":" + std::to_string(line[idx]);
    }

private:
    std::set<std::string> seen;
    std::vector<std::string> lines_cache;

    // Präprozessorzeilen (auch mehrzeilige Makros) leeräumen: sie sind keine
    // C++-Anweisungen und würden den Scanner aus dem Takt bringen.
    static std::string strip_preprocessor(const std::string& in) {
        std::string out = in;
        std::size_t i = 0;
        while (i < out.size()) {
            std::size_t ende = out.find('\n', i);
            if (ende == std::string::npos) ende = out.size();
            std::size_t start = i;
            while (start < ende && (out[start] == ' ' || out[start] == '\t')) ++start;
            if (start < ende && out[start] == '#') {
                bool weiter = true;
                while (weiter) {
                    weiter = ende > start && out[ende - 1] == '\\';
                    for (std::size_t k = i; k < ende; ++k) out[k] = ' ';
                    if (!weiter) break;
                    i = ende + 1;
                    ende = out.find('\n', i);
                    if (ende == std::string::npos) ende = out.size();
                }
            }
            i = ende + 1;
        }
        return out;
    }

    static std::string include_target(const std::string& raw_line) {
        std::size_t p = raw_line.find('#');
        if (p == std::string::npos) return std::string();
        ++p;
        while (p < raw_line.size() && (raw_line[p] == ' ' || raw_line[p] == '\t')) ++p;
        if (raw_line.compare(p, 7, "include") != 0) return std::string();
        p += 7;
        while (p < raw_line.size() && (raw_line[p] == ' ' || raw_line[p] == '\t')) ++p;
        if (p >= raw_line.size() || raw_line[p] != '"') return std::string();
        const std::size_t ende = raw_line.find('"', p + 1);
        if (ende == std::string::npos) return std::string();
        return raw_line.substr(p + 1, ende - p - 1);
    }

    void expand(const std::string& root, const std::string& path, int depth) {
        if (depth > 16 || seen.count(path)) return;
        std::string raw;
        if (!read_text(path, raw)) return;
        seen.insert(path);
        files.insert(path.substr(root.size() + 1));
        const std::vector<std::string> roh = split_lines(raw);
        const std::vector<std::string> code = split_lines(strip_code(raw));
        for (std::size_t i = 0; i < code.size(); ++i) {
            const std::string ziel = include_target(roh[i]);
            if (!ziel.empty() && ziel.size() > 2 &&
                ziel.compare(ziel.size() - 2, 2, ".h") == 0) {
                const std::string kandidat = root + "/src/" + ziel;
                std::string probe;
                if (read_text(kandidat, probe)) {
                    expand(root, kandidat, depth + 1);
                    continue;
                }
                const std::size_t slash = path.find_last_of('/');
                const std::string relativ =
                    (slash == std::string::npos ? std::string(".") : path.substr(0, slash)) +
                    "/" + ziel;
                if (read_text(relativ, probe)) {
                    expand(root, relativ, depth + 1);
                    continue;
                }
            }
            lines_cache.push_back(code[i]);
            file.push_back(path.substr(root.size() + 1));
            line.push_back(static_cast<int>(i) + 1);
        }
    }
};

// ---------------------------------------------------------------------------
//  Scanner: freie Funktionen (Deklaration/Definition) und Aufrufe sammeln.
// ---------------------------------------------------------------------------
struct FuncSite {
    std::size_t pos = 0;
    bool definition = false;
    bool is_static = false;
};

struct ScanResult {
    std::map<std::string, std::vector<FuncSite>> functions;
    std::map<std::string, std::vector<std::size_t>> calls;
};

static bool keyword(const std::string& w) {
    static const std::set<std::string> woerter = {
        "if", "for", "while", "switch", "catch", "return", "else", "do", "case",
        "sizeof", "alignof", "decltype", "typeid", "throw", "new", "delete",
        "static_assert", "assert", "and", "or", "not", "co_await", "co_return"};
    return woerter.count(w) != 0;
}

static std::string first_token(const std::string& s) {
    std::size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\n')) ++a;
    std::size_t b = a;
    while (b < s.size() && is_ident(s[b])) ++b;
    return s.substr(a, b - a);
}

static std::string trim(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\n' || s[a] == '\r')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\n' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}

static ScanResult scan(const std::string& text) {
    ScanResult result;
    // Rahmenart je geschweifter Klammer: Klasse, Funktionsrumpf oder sonstiges
    // (Namespace, Initialisierer). Deklarationen INNERHALB eines Rumpfes zählen
    // nicht: "std::string s(n, '\0');" sieht aus wie eine Funktionsdeklaration
    // (most vexing parse), ist aber eine Variable.
    enum class Frame { Other, Class, Function };
    std::vector<Frame> frame;
    std::vector<std::size_t> frame_open;
    std::vector<std::pair<std::size_t, std::size_t>> class_ranges;
    int class_depth = 0;
    int function_depth = 0;
    int paren = 0;
    std::size_t stmt = 0;

    auto classify = [&](std::size_t ende, bool definition) {
        const std::string s = trim(text.substr(stmt, ende - stmt));
        if (s.empty()) {
            // Nackter Block "{ ... }": kein Kopf, aber der Rahmen muss zählen,
            // sonst hebt sein } eine Ebene zu viel auf.
            if (definition) { frame.push_back(Frame::Other); frame_open.push_back(ende); }
            return;
        }
        // Erste Klammer auf Klammertiefe 0 - das ist der Funktionsname.
        int tiefe = 0;
        std::size_t open = std::string::npos;
        bool zuweisung = false;
        for (std::size_t k = 0; k < s.size(); ++k) {
            if (s[k] == '(') {
                if (tiefe == 0) { open = k; break; }
                ++tiefe;
            } else if (s[k] == ')') {
                --tiefe;
            } else if (s[k] == '=' && tiefe == 0) {
                zuweisung = true;
            }
        }
        if (open == std::string::npos) {
            if (definition) {
                const std::string kopf = first_token(s);
                const bool klasse = kopf == "struct" || kopf == "class" || kopf == "union" ||
                                    (kopf == "template" &&
                                     (s.find("struct ") != std::string::npos ||
                                      s.find("class ") != std::string::npos));
                frame.push_back(klasse ? Frame::Class : Frame::Other);
                frame_open.push_back(ende);
                if (klasse) ++class_depth;
            }
            return;
        }
        const std::string kopf = first_token(s);
        std::size_t a = open;
        while (a > 0 && (s[a - 1] == ' ' || s[a - 1] == '\t' || s[a - 1] == '\n')) --a;
        std::size_t b = a;
        while (b > 0 && is_ident(s[b - 1])) --b;
        const std::string name = s.substr(b, a - b);
        const std::string davor = b > 0 ? trim(s.substr(0, b)) : std::string();
        // Sieht das wie eine Funktion aus? Alles andere (Lambda, Aufruf,
        // Kontrollstruktur, Variable mit Konstruktor-Klammern) ist es nicht.
        bool funktion = !zuweisung && !name.empty() && !keyword(name) && b > 0 &&
                        !davor.empty() &&
                        davor[davor.size() - 1] != '.' && davor[davor.size() - 1] != '>' &&
                        davor[davor.size() - 1] != ':' && davor[davor.size() - 1] != '=' &&
                        kopf != "return" && kopf != "else" && kopf != "case" &&
                        kopf != "throw" && kopf != "delete" && kopf != "goto" &&
                        kopf != "co_await";
        // Der Rahmen muss IMMER zum passenden } gehören, auch wenn die
        // Anweisung keine Funktion ist - sonst zählt der Rumpf falsch mit.
        if (definition) {
            frame.push_back(funktion ? Frame::Function : Frame::Other);
            frame_open.push_back(ende);
            if (funktion) ++function_depth;
        }
        if (!funktion) return;
        if (class_depth > 0) return;                 // Mitglied: andere Regeln
        // Deklarationen im Rumpf sind Variablen mit Konstruktor-Klammern,
        // keine Vorwärtsdeklarationen - sie dürfen keinen Anker setzen.
        if (!definition && function_depth > 0) return;
        FuncSite site;
        // Offset des Namens in der Originalzeichenkette: Anfang der ungetrimmten
        // Anweisung + Lage des getrimmten Kopfes + Lage des Namens darin.
        site.pos = stmt + text.substr(stmt, ende - stmt).find(s) + b;
        site.definition = definition;
        site.is_static = kopf == "static";
        result.functions[name].push_back(site);
    };

    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '(') { ++paren; continue; }
        if (c == ')') { if (paren > 0) --paren; continue; }
        if (paren != 0) continue;
        if (c == ';') { classify(i, false); stmt = i + 1; continue; }
        if (c == '{') { classify(i, true); stmt = i + 1; continue; }
        if (c == '}') {
            if (!frame.empty()) {
                if (frame.back() == Frame::Class) {
                    --class_depth;
                    class_ranges.emplace_back(frame_open.back(), i);
                } else if (frame.back() == Frame::Function) {
                    --function_depth;
                }
                frame.pop_back();
                frame_open.pop_back();
            }
            stmt = i + 1;
            continue;
        }
        // public:/private:/protected: und case-Marken beenden eine Anweisung.
        if (c == ':') {
            const std::string s = trim(text.substr(stmt, i - stmt));
            if (s == "public" || s == "private" || s == "protected" || s == "default" ||
                s.compare(0, 5, "case ") == 0)
                stmt = i + 1;
        }
    }

    // Klassenbereiche markieren: Aufrufe darin sind Mitgliedsaufrufe.
    std::vector<unsigned char> in_class(text.size(), 0);
    for (const auto& r : class_ranges)
        for (std::size_t k = r.first; k < r.second && k < text.size(); ++k) in_class[k] = 1;

    for (std::size_t i = 0; i < text.size(); ++i) {
        if (!is_ident(text[i]) || (i > 0 && is_ident(text[i - 1]))) continue;
        std::size_t ende = i;
        while (ende < text.size() && is_ident(text[ende])) ++ende;
        const std::string name = text.substr(i, ende - i);
        std::size_t next = ende;
        while (next < text.size() && (text[next] == ' ' || text[next] == '\t' || text[next] == '\n')) ++next;
        if (next >= text.size() || text[next] != '(') { i = ende - 1; continue; }
        std::size_t prev = i;
        while (prev > 0 && (text[prev - 1] == ' ' || text[prev - 1] == '\t' || text[prev - 1] == '\n')) --prev;
        const char davor = prev > 0 ? text[prev - 1] : '\0';
        if (davor == '.' || davor == '>' || davor == ':') { i = ende - 1; continue; }
        if (!in_class[i]) result.calls[name].push_back(i);
        i = ende - 1;
    }
    return result;
}

struct Violation {
    std::string name;
    std::string use;
    std::string anchor;
};

static std::vector<Violation> undeclared_uses(const TranslationUnit& tu, const ScanResult& scan_result) {
    std::vector<Violation> bad;
    for (const auto& kv : scan_result.functions) {
        std::size_t anchor = kv.second.front().pos;
        for (const FuncSite& site : kv.second) anchor = std::min(anchor, site.pos);
        const auto it = scan_result.calls.find(kv.first);
        if (it == scan_result.calls.end() || it->second.empty()) continue;
        const std::size_t use = *std::min_element(it->second.begin(), it->second.end());
        if (use < anchor) bad.push_back({kv.first, tu.where(use), tu.where(anchor)});
    }
    return bad;
}

static std::vector<Violation> static_mismatches(const TranslationUnit& tu, const ScanResult& scan_result) {
    std::vector<Violation> bad;
    for (const auto& kv : scan_result.functions) {
        std::vector<FuncSite> sites = kv.second;
        std::sort(sites.begin(), sites.end(),
                  [](const FuncSite& a, const FuncSite& b) { return a.pos < b.pos; });
        bool extern_deklariert = false;
        for (const FuncSite& site : sites) {
            if (!site.definition && !site.is_static) extern_deklariert = true;
            if (site.definition && site.is_static && extern_deklariert) {
                bad.push_back({kv.first, tu.where(site.pos), tu.where(sites.front().pos)});
                break;
            }
        }
    }
    return bad;
}

// Der Scanner muss die Regeln selbst beherrschen, sonst prüft er nichts.
static void scanner_self_test() {
    std::printf("== Scanner-Selbstprüfung ==\n");
    TranslationUnit tu;   // nur für where() - hier reicht der Text
    {
        const std::string gut = "void f();\nvoid g() { f(); }\nvoid f() {}\n";
        const auto r = scan(gut);
        check("Deklaration vor Aufruf ist gültig", undeclared_uses(tu, r).empty());
    }
    {
        const std::string schlecht = "void g() { f(); }\nvoid f() {}\n";
        const auto r = scan(schlecht);
        const auto bad = undeclared_uses(tu, r);
        check("Aufruf vor jeder Deklaration wird gefunden",
              bad.size() == 1 && bad[0].name == "f");
    }
    {
        const std::string schlecht = "void f();\nstatic void f() {}\n";
        const auto r = scan(schlecht);
        const auto bad = static_mismatches(tu, r);
        check("static nach extern wird gefunden", bad.size() == 1 && bad[0].name == "f");
    }
    {
        const std::string gut = "static void f() {}\nvoid f();\n";
        const auto r = scan(gut);
        check("extern nach static ist gültig (interne Bindung bleibt)",
              static_mismatches(tu, r).empty());
    }
    {
        const std::string gut =
            "struct S {\n    void m() { helper(); }\n    int wert() const { return 1; }\n};\n"
            "void helper() {}\n";
        const auto r = scan(gut);
        check("Klassenmitglieder lösen keinen Alarm aus",
              undeclared_uses(tu, r).empty() && static_mismatches(tu, r).empty());
    }
    {
        const std::string gut =
            "void run() {\n    auto job = []() { return 1; };\n    int x = job();\n"
            "    for (int i = 0; i < 3; ++i) { if (x) { x = 0; } }\n}\n";
        const auto r = scan(gut);
        check("Lambdas und Kontrollstrukturen sind keine Funktionen",
              r.functions.count("job") == 0 && r.functions.count("if") == 0 &&
              r.functions.count("for") == 0);
    }
    {
        const std::string text = strip_code(
            "int a; // int b;\n/* int c;\n   int d; */\nint e;\n"
            "const char* t = R\"X(int f;\nint g;)X\";\nint h;\n");
        check("Kommentare, Literale und Rohtext verschwinden",
              text.find("int b;") == std::string::npos &&
              text.find("int d;") == std::string::npos &&
              text.find("int f;") == std::string::npos &&
              text.find("int e;") != std::string::npos &&
              text.find("int h;") != std::string::npos);
        check("Zeilenzahl bleibt beim Streichen erhalten",
              split_lines(text).size() == 8);
    }
    {
        const std::string mehrzeilig =
            "static int breit(int a,\n                 int b) {\n    return a + b;\n}\n"
            "int ruf() { return breit(1, 2); }\n";
        const auto r = scan(mehrzeilig);
        check("mehrzeilige Köpfe werden erkannt",
              r.functions.count("breit") == 1 && r.functions.at("breit").at(0).is_static &&
              undeclared_uses(tu, r).empty());
    }
}

int main(int argc, char** argv) {
    const std::string root = argc > 1 ? argv[1] : ".";
    scanner_self_test();

    std::printf("== Echte Übersetzungseinheit (editor_main.cpp + Header) ==\n");
    TranslationUnit tu;
    tu.build(root);
    check("Editor-Quelle gelesen", tu.text.size() > 100000);
    check("F11-Header ist Teil der Einheit",
          tu.files.count("src/editor/script_dialog_win.h") == 1);
    check("B9-Fenster-Header sind Teil der Einheit",
          tu.files.count("src/editor/colors_dialog_win.h") == 1 &&
          tu.files.count("src/editor/first_run_dialog_win.h") == 1 &&
          tu.files.count("src/editor/help_dialog_win.h") == 1 &&
          tu.files.count("src/editor/undo_history_win.h") == 1);

    const ScanResult result = scan(tu.text);
    check("Scanner findet die bekannten Editor-Funktionen",
          result.functions.count("db_apply") == 1 &&
          result.functions.count("sc_paste") == 1 &&
          result.functions.count("first_run_refresh") == 1 &&
          result.functions.count("open_colors_dialog") == 1);

    const auto uses = undeclared_uses(tu, result);
    for (const Violation& v : uses)
        std::printf("      %s: erster Aufruf %s, Deklaration/Definition erst %s\n",
                    v.name.c_str(), v.use.c_str(), v.anchor.c_str());
    check("jede freie Funktion ist vor dem ersten Aufruf deklariert", uses.empty());

    const auto mismatch = static_mismatches(tu, result);
    for (const Violation& v : mismatch)
        std::printf("      %s: static-Definition %s nach nicht-statischer Deklaration %s\n",
                    v.name.c_str(), v.use.c_str(), v.anchor.c_str());
    check("keine static-Definition nach nicht-statischer Deklaration", mismatch.empty());

    std::printf("== Die beiden bekannten Fehler bleiben ausgeschlossen ==\n");
    {
        const auto it = result.functions.find("sc_snapshot");
        const auto call = result.calls.find("sc_snapshot");
        bool ok = it != result.functions.end() && call != result.calls.end();
        if (ok) {
            std::size_t anchor = it->second.front().pos;
            for (const FuncSite& s : it->second) anchor = std::min(anchor, s.pos);
            ok = anchor <= *std::min_element(call->second.begin(), call->second.end());
        }
        check("sc_snapshot ist vor sc_paste deklariert", ok);
    }
    {
        const auto it = result.functions.find("sc_push_undo");
        const auto call = result.calls.find("sc_push_undo");
        bool ok = it != result.functions.end() && call != result.calls.end();
        if (ok) {
            std::size_t anchor = it->second.front().pos;
            for (const FuncSite& s : it->second) anchor = std::min(anchor, s.pos);
            ok = anchor <= *std::min_element(call->second.begin(), call->second.end());
        }
        check("sc_push_undo ist vor sc_paste deklariert", ok);
    }
    {
        const auto it = result.functions.find("first_run_refresh");
        bool ok = it != result.functions.end();
        if (ok) {
            ok = false;
            for (const FuncSite& s : it->second)
                if (s.definition && !s.is_static) ok = true;
        }
        check("first_run_refresh ist nicht static definiert (Vorwärtsdeklaration)", ok);
    }

    std::printf("\n%d Prüfungen, %d Fehler\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
