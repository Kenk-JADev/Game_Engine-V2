#pragma once
// ============================================================================
//  B9: Tastenkürzel-Übersicht (F1, zweiter Reiter).
//
//  Die Kürzel standen bisher verstreut: ein Teil im F1-Text, ein Teil in den
//  Menüzeilen, ein Teil nur im Code. Dieser Katalog ist die eine Liste, aus der
//  die Übersicht gebaut wird. `command` nennt die Menü-Kennung im Editor
//  (leer bei Tasten, die direkt in handle_shortcuts behandelt werden).
//
//  tools/shortcut_catalog_test.cpp prüft den Katalog gegen editor_main.cpp:
//  jede genannte Kennung muss definiert UND behandelt sein, und jede F-Taste,
//  die der Editor auswertet, muss hier stehen. Eine neue Taste ohne Eintrag
//  fällt damit im Test auf, nicht erst beim Nutzer.
// ============================================================================

#include <string>
#include <vector>

namespace rune::editor {

struct ShortcutEntry {
    const char* keys;      // wie man drückt ("Strg+Z", "Umschalt+F4")
    const char* action;    // was passiert
    const char* group;     // Überschrift in der Übersicht
    const char* context;   // wo es gilt
    const char* command;   // Menü-Kennung oder "" (direkte Tastenbehandlung)
};

// Reihenfolge = Reihenfolge in der Übersicht.
inline const std::vector<ShortcutEntry>& shortcut_catalog() {
    static const std::vector<ShortcutEntry> eintraege = {
        // Datei und Playtest
        {"Strg+S", "Karte speichern", "Datei & Playtest", "Editor", "ID_MENU_SAVE"},
        {"F4", "Playtest starten", "Datei & Playtest", "Editor", "ID_MENU_PLAYTEST"},
        {"Umschalt+F4", "Playtest-Optionen", "Datei & Playtest", "Editor", "ID_MENU_PLAYTEST_OPTIONS"},
        {"F12", "Screenshot nach log\\editor_shot_N.bmp", "Datei & Playtest", "Editor", ""},

        // Bearbeiten
        {"Strg+Z", "Rückgängig", "Bearbeiten", "Editor (nicht im Textfeld)", "ID_MENU_EDIT_UNDO"},
        {"Strg+Y", "Wiederholen", "Bearbeiten", "Editor (nicht im Textfeld)", "ID_MENU_EDIT_REDO"},
        {"Strg+X", "Marker oder markierten Bereich ausschneiden", "Bearbeiten", "Editor (nicht im Textfeld)", "ID_MENU_EDIT_CUT"},
        {"Strg+C", "Marker oder markierten Bereich kopieren", "Bearbeiten", "Editor (nicht im Textfeld)", "ID_MENU_EDIT_COPY"},
        {"Strg+V", "Marker oder Bereichskopie einfügen", "Bearbeiten", "Editor (nicht im Textfeld)", "ID_MENU_EDIT_PASTE"},
        {"Strg+D", "Objekt oder markierte Bereichsobjekte duplizieren", "Bearbeiten", "3D-Ansicht (nicht im Textfeld)", ""},
        {"Entf", "Marker löschen (ohne Objektauswahl: Objekt)", "Bearbeiten", "3D-Ansicht", "ID_MENU_EDIT_DELETE"},

        // Karte und Daten
        {"F2", "Karten-Eigenschaften", "Karte & Daten", "Editor", "ID_MENU_MAPPROPS"},
        {"F9", "Datenbank (13 Register)", "Karte & Daten", "Editor", "ID_MENU_DATABASE"},
        {"F10", "Probleme (Fehler/Warnungen)", "Karte & Daten", "Editor", "ID_MENU_PROBLEMS"},
        {"F11", "Script-Editor", "Karte & Daten", "Editor", "ID_MENU_SCRIPTS"},

        // Werkzeuge
        {"F3", "Materialbase", "Werkzeuge", "Editor", "ID_MENU_MATERIALS"},
        {"F5", "NPCs, Schilder und Objekte platzieren", "Werkzeuge", "Editor", "ID_MENU_PLACEMENT"},
        {"F6", "Event-Editor", "Werkzeuge", "Editor", "ID_MENU_EVENTS"},
        {"F7", "Tileset-Editor", "Werkzeuge", "Editor", "ID_MENU_TILESET"},
        {"F8", "Sound-Test", "Werkzeuge", "Editor", "ID_MENU_SOUNDTEST"},
        {"R", "Auswahl drehen (im Setzen-Modus: Vorschau)", "Werkzeuge", "3D-Ansicht", ""},
        {"Umschalt+R", "Fein drehen in 5-Grad-Schritten", "Werkzeuge", "3D-Ansicht", ""},
        {"G", "Raster umschalten (1 / 0,5 / 0,25 / wirklich aus)", "Werkzeuge", "3D-Ansicht", ""},
        {"Linksklick", "Boden oder Höhe malen", "Werkzeuge", "Mal-Modus", ""},
        {"Umschalt+Klick", "Radierer (Boden) bzw. Senke (Höhe) beim Malen", "Werkzeuge", "Mal-Modus", ""},
        {"+", "Pinsel größer (Boden/Höhe)", "Werkzeuge", "3D-Ansicht", ""},
        {"-", "Pinsel kleiner (Boden/Höhe)", "Werkzeuge", "3D-Ansicht", ""},
        {"Esc", "Auswahl aufheben", "Werkzeuge", "3D-Ansicht", ""},
        {"Enter", "Objekt-Eigenschaften übernehmen", "Werkzeuge", "3D-Ansicht", ""},
        {"Pfeiltasten", "Objekt oder Event/NPC um eine Rasterzelle schieben", "Werkzeuge", "3D-Ansicht", ""},

        // Kamera
        {"W/A/S/D", "Kamera bewegen", "Kamera & Ansicht", "3D-Ansicht", ""},
        {"Q/E", "Höhe (Draufsicht: Zoom)", "Kamera & Ansicht", "3D-Ansicht", ""},
        {"Umschalt", "Schneller bewegen", "Kamera & Ansicht", "3D-Ansicht", ""},
        {"Mausrad", "Zoom (Draufsicht: sichtbare Fläche)", "Kamera & Ansicht", "3D-Ansicht", ""},
        {"Umschalt+Rad", "Kamerahöhe in der Perspektive", "Kamera & Ansicht", "3D-Ansicht", ""},
        {"Rechte Maustaste", "Umsehen (Draufsicht: Karte schieben)", "Kamera & Ansicht", "3D-Ansicht", ""},
        {"Strg+0", "Orthografische Draufsicht ein/aus", "Kamera & Ansicht", "3D-Ansicht", "ID_MENU_TOP_DOWN"},
        {"F", "Objekt oder Event/NPC zentrieren", "Kamera & Ansicht", "3D-Ansicht", "ID_MENU_FOCUS_SELECTION"},

        // Ansicht
        {"F1", "Hilfe zum Fenster, das vorne ist (im Hauptfenster: Bedienung)",
         "Ansicht & Hilfe", "Editor und Dialoge", "ID_MENU_HELP"},
        {"F1 im Dialog", "Erklärung des Dialogs (Reiter Dialoge)", "Ansicht & Hilfe",
         "Dialog", "ID_MENU_HELP_CONTEXT"},
        {"Umschalt+F1", "Direkt zur Kürzel-Übersicht", "Ansicht & Hilfe", "Editor", "ID_MENU_SHORTCUTS"},
        {"Strg+Umschalt+H", "Verlauf (Undo-Schritte mit Namen)", "Ansicht & Hilfe", "Editor", "ID_MENU_UNDO_HISTORY"},

        // Dialoge
        {"Strg+F", "Suchfeld", "In Dialogen", "Script-Editor (F11)", ""},
        {"F3", "Weitersuchen", "In Dialogen", "Script-Editor (F11)", ""},
        {"Strg+H", "Ersetzen (mit Umlauf)", "In Dialogen", "Script-Editor (F11)", ""},
        {"Strg+G", "Zu Fehlerzeile springen", "In Dialogen", "Script-Editor (F11)", ""},
        {"Strg+S", "Script speichern", "In Dialogen", "Script-Editor (F11)", ""},
        {"Strg+A", "Alle Befehle wählen", "In Dialogen", "Event-Editor (F6)", ""},
        {"Strg+Z", "Eintrag/Änderung rückgängig", "In Dialogen", "Datenbank (F9)", ""},
        {"Strg+Y", "Wiederholen", "In Dialogen", "Datenbank (F9)", ""},
        {"Strg+Z", "Listen-Operation rückgängig (nicht Tippen im Code)", "In Dialogen", "Script-Editor (F11)", ""},
        {"Strg+Y", "Listen-Operation wiederholen", "In Dialogen", "Script-Editor (F11)", ""},
        {"Tab", "Nächstes Feld (Fokus wird nachgeführt)", "In Dialogen", "F6/F7/F9/F11", ""},
        {"Esc", "Suchtreffer-Fenster schließen", "In Dialogen", "Globale Suche", ""},
    };
    return eintraege;
}

inline std::vector<std::string> shortcut_groups() {
    std::vector<std::string> gruppen;
    for (const ShortcutEntry& e : shortcut_catalog()) {
        bool da = false;
        for (const std::string& g : gruppen) if (g == e.group) { da = true; break; }
        if (!da) gruppen.emplace_back(e.group);
    }
    return gruppen;
}

// Kleinschreibung für die Suche (ASCII; Umlaute bleiben bytegleich, damit
// "Löschen" und "löschen" über 'sch' gefunden werden).
inline char shortcut_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

inline bool shortcut_contains_folded(const std::string& text, const std::string& needle) {
    if (needle.empty()) return true;
    if (needle.size() > text.size()) return false;
    for (std::size_t i = 0; i + needle.size() <= text.size(); ++i) {
        bool gleich = true;
        for (std::size_t k = 0; k < needle.size(); ++k) {
            if (shortcut_lower(text[i + k]) != shortcut_lower(needle[k])) { gleich = false; break; }
        }
        if (gleich) return true;
    }
    return false;
}

// Suche über Kürzel, Wirkung und Kontext - nicht über die Gruppenüberschrift,
// sonst lieferte "Editor" fast alles.
inline bool shortcut_matches(const ShortcutEntry& entry, const std::string& needle) {
    if (needle.empty()) return true;
    return shortcut_contains_folded(entry.keys, needle) ||
           shortcut_contains_folded(entry.action, needle) ||
           shortcut_contains_folded(entry.context, needle);
}

// Eine Zeile der Übersicht: Kürzel links, Wirkung rechts, Kontext in Klammern.
inline std::string shortcut_row_text(const ShortcutEntry& entry) {
    std::string zeile = entry.keys;
    const std::size_t breite = 18;
    if (zeile.size() < breite) zeile.append(breite - zeile.size(), ' ');
    else zeile += "  ";
    zeile += entry.action;
    if (entry.context && *entry.context && std::string(entry.context) != "Editor")
        zeile += "  [" + std::string(entry.context) + "]";
    return zeile;
}

// Klartext für den Reiter "Tastenkürzel" (und für Tests). `needle` filtert.
inline std::string shortcut_overview_text(const std::string& needle = std::string()) {
    std::string text;
    std::size_t treffer = 0;
    for (const std::string& gruppe : shortcut_groups()) {
        std::string block;
        for (const ShortcutEntry& e : shortcut_catalog()) {
            if (gruppe != e.group || !shortcut_matches(e, needle)) continue;
            block += "  " + shortcut_row_text(e) + "\n";
            ++treffer;
        }
        if (block.empty()) continue;
        text += gruppe + "\n" + block + "\n";
    }
    if (treffer == 0) return "Kein Kürzel passt zur Suche.\n";
    return text;
}

inline std::size_t shortcut_count(const std::string& needle = std::string()) {
    std::size_t n = 0;
    for (const ShortcutEntry& e : shortcut_catalog()) if (shortcut_matches(e, needle)) ++n;
    return n;
}

} // namespace rune::editor
