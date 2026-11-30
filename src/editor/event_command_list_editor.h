#pragma once
// ============================================================================
//  B4: Grafische Listen-Editoren für Mehrzeiler-Befehle (Wahlzweige, Shop-Waren,
//  Bewegungsroute). Das Modell ist eine Zeilenliste; die Mehrzeiler-Textform
//  (eine Zeile je Eintrag) bleibt die Serialisierung, damit bestehende Daten
//  unverändert round-trippen und die Engine weiterarbeitet. Der Editor zeigt die
//  Zeilen als Liste mit Neu/Löschen/Hoch/Runter statt als Freitext-Mehrzeiler.
//
//  Ohne Win32, damit Zerlegen/Zusammenfügen/Umsortieren kopflos prüfbar sind
//  (tools/json_test.cpp).
// ============================================================================

#include <string>
#include <vector>
#include <cstddef>
#include <cstdlib>

namespace rune::editor {

// Text (LF/CRLF) in Zeilen zerlegen. Eine leere Eingabe ergibt eine leere Liste;
// leere Zeilen am Ende fallen weg, innere Leerzeilen bleiben erhalten.
inline std::vector<std::string> ec_list_split(const std::string& text) {
    std::vector<std::string> rows;
    std::string cur;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '\r') {
            if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
            rows.push_back(cur); cur.clear();
        } else if (c == '\n') {
            rows.push_back(cur); cur.clear();
        } else {
            cur += c;
        }
    }
    rows.push_back(cur);
    while (!rows.empty() && rows.back().empty()) rows.pop_back();
    return rows;
}

// Zeilen wieder zu Mehrzeiler-Text (LF) zusammenfügen — die Befehls-Serialisierung.
inline std::string ec_list_join(const std::vector<std::string>& rows) {
    std::string out;
    for (size_t i = 0; i < rows.size(); ++i) {
        if (i) out += '\n';
        out += rows[i];
    }
    return out;
}

// Zeile umsortieren (from -> to); Indizes werden geklemmt, Gleichheit ist No-Op.
inline void ec_list_move(std::vector<std::string>& rows, int from, int to) {
    const int n = static_cast<int>(rows.size());
    if (n == 0 || from < 0 || from >= n) return;
    if (to < 0) to = 0;
    if (to >= n) to = n - 1;
    if (from == to) return;
    const std::string item = rows[static_cast<size_t>(from)];
    rows.erase(rows.begin() + from);
    rows.insert(rows.begin() + to, item);
}

inline void ec_list_remove(std::vector<std::string>& rows, int index) {
    if (index < 0 || index >= static_cast<int>(rows.size())) return;
    rows.erase(rows.begin() + index);
}

// Shop-Zeile "Item,Preis": Item links vom Komma, Preis rechts (fehlt/ungültig => 0).
struct EcShopGood { std::string item; int price = 0; };

inline std::string ec_list_trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) --b;
    return s.substr(a, b - a);
}

inline EcShopGood ec_shop_parse(const std::string& line) {
    EcShopGood g;
    const size_t comma = line.find(',');
    if (comma == std::string::npos) { g.item = ec_list_trim(line); return g; }
    g.item = ec_list_trim(line.substr(0, comma));
    const std::string p = ec_list_trim(line.substr(comma + 1));
    g.price = p.empty() ? 0 : std::atoi(p.c_str());
    return g;
}

inline std::string ec_shop_format(const std::string& item, int price) {
    return item + "," + std::to_string(price);
}

} // namespace rune::editor
