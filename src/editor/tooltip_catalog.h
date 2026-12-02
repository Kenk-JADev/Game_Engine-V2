#pragma once
// ============================================================================
//  B9: Tooltips für die Controls des Editors.
//
//  Die Werkzeugleiste hatte schon Texte (TBSTYLE_TOOLTIPS). Alles andere nicht:
//  wer nicht wusste, was "Anzahl ändern" oder "Terrain-Tag" tut, musste raten.
//  Hier steht je Control ein kurzer Satz - eine Quelle für alle Fenster.
//
//  Warum Zahlen UND Namen? Die Kennungen liegen als enum in editor_main.cpp
//  bzw. in den Fenster-Headern, nicht in einem gemeinsamen Header. Der Katalog
//  nennt darum beide Schreibweisen; tools/tooltip_test.cpp prüft gegen die
//  Quellen, dass jeder Name mit genau diesem Wert definiert ist. Verschiebt
//  jemand eine Kennung, fällt der Test um - nicht der Nutzer.
//
//  `offset` deckt Reihen ab (IDFR_GO + Schritt): geprüft wird name == id-offset.
//
//  Eingebunden auf Dateiebene (eigener Namespace).
// ============================================================================

#include <string>
#include <vector>

namespace rune::editor {

// Anzeigeregeln des Tooltip-Controls (96-DPI-Entwurf bzw. Millisekunden).
constexpr int TOOLTIP_MAX_WIDTH = 360;     // Umbruch statt einer langen Zeile
constexpr int TOOLTIP_INITIAL_MS = 450;    // nicht bei jedem Mausflug aufpoppen
constexpr int TOOLTIP_AUTOPOP_MS = 9000;   // lang genug für zwei Sätze
constexpr int TOOLTIP_RESHOW_MS = 120;

struct TooltipSpec {
    int id;                 // Control-Kennung im Fenster
    int offset;             // Abstand zur benannten Kennung (Reihen), sonst 0
    const char* id_name;    // Name der Kennung in den Quellen
    const char* area;       // Fenster, zu dem das Control gehört
    const char* text;       // was es tut, in einem bis zwei Sätzen
};

inline const std::vector<TooltipSpec>& tooltip_catalog() {
    static const std::vector<TooltipSpec> eintraege = {
        // ------------------------------------------------ Hauptfenster
        {3001, 0, "IDC_PREFAB_LIST", "Hauptfenster",
         "Vorlagen für den Setzen-Modus. Klick wählt, der nächste Klick in die 3D-Ansicht setzt."},
        {3004, 0, "IDC_BTN_ROTATE", "Hauptfenster",
         "Dreht die Auswahl um 90 Grad (R). Im Setzen-Modus dreht es die Vorschau."},
        {3010, 0, "IDC_OBJ_LIST", "Hauptfenster",
         "Objekte der Karte. Klick wählt, Entf löscht, die Felder rechts ändern es."},
        {3040, 0, "IDC_MARKER_LIST", "Hauptfenster",
         "Events und NPCs der Karte. Doppelklick öffnet den passenden Editor."},
        {3027, 0, "IDC_MAPTREE", "Hauptfenster",
         "Karten und Gruppen des Projekts. Rechtsklick: neue Karte, Gruppe, umbenennen, löschen."},
        {3011, 0, "IDC_ED_X", "Hauptfenster",
         "X-Position in Metern. Erst Übernehmen schreibt sie in die Karte."},
        {3012, 0, "IDC_ED_Z", "Hauptfenster",
         "Z-Position (Tiefe) in Metern. Erst Übernehmen schreibt sie in die Karte."},
        {3013, 0, "IDC_ED_ROT", "Hauptfenster",
         "Drehung um die Hochachse in Grad. 0 zeigt in die Standardrichtung."},
        {3023, 0, "IDC_ED_TEX", "Hauptfenster",
         "Textur des Objekts, relativ zum Texturordner des Projekts."},
        {3014, 0, "IDC_BTN_APPLY", "Hauptfenster",
         "Übernimmt die Felder in das gewählte Objekt - ein Schritt im Verlauf (Strg+Z)."},
        {3038, 0, "IDC_BTN_INSP_PLACEMENT", "Hauptfenster",
         "Öffnet NPCs, Schilder und Objekte (F5)."},
        {3039, 0, "IDC_BTN_INSP_EVENTS", "Hauptfenster",
         "Öffnet den Event-Editor (F6)."},
        {3042, 0, "IDC_BTN_ERROR", "Hauptfenster",
         "Fehler und Warnungen der Karte. Klick öffnet die Liste (F10)."},

        // ------------------------------------------------ Datenbank (F9)
        {8002, 0, "IDDB_TABS", "Datenbank (F9)",
         "Bereiche wie in XP. Schalter und Variablen pflegen nur Namen zu Nummern."},
        {8001, 0, "IDDB_LIST", "Datenbank (F9)",
         "Einträge des Bereichs. Rechtsklick bietet Neu, Kopieren und Löschen."},
        {8012, 0, "IDDB_GOLD", "Datenbank (F9)",
         "Startgold einer neuen Spielrunde. Steht unabhängig vom gewählten Bereich."},
        {8050, 0, "IDDB_NEW", "Datenbank (F9)",
         "Legt einen neuen Eintrag am Ende der Liste an."},
        {8051, 0, "IDDB_DEL", "Datenbank (F9)",
         "Löscht den gewählten Eintrag samt Zusatzdaten. Strg+Z holt ihn zurück."},
        {8056, 0, "IDDB_MAX", "Datenbank (F9)",
         "Setzt die Anzahl der Einträge (XP: Change Maximum). Weniger löscht die letzten."},
        {8052, 0, "IDDB_SAVE", "Datenbank (F9)",
         "Schreibt database.json. Bis dahin gilt jede Änderung nur in diesem Fenster."},
        {8053, 0, "IDDB_RELOAD", "Datenbank (F9)",
         "Liest database.json neu - ungespeicherte Änderungen gehen verloren."},
        {8082, 0, "IDDB_BIG", "Datenbank (F9)",
         "Großes JSON-Feld, etwa die Befehle eines gemeinsamen Events. Wird beim Übernehmen geprüft."},

        // ------------------------------------------------ Script-Editor (F11)
        {6001, 0, "IDSC_LIST", "Script-Editor (F11)",
         "Reihenfolge der Scripts: sie bestimmt, was beim Start zuerst definiert wird. Ziehen hängt um."},
        {6002, 0, "IDSC_NEW", "Script-Editor (F11)",
         "Legt ein leeres Script nach der Auswahl an."},
        {6003, 0, "IDSC_DEL", "Script-Editor (F11)",
         "Löscht das gewählte Script. Strg+Z holt es zurück."},
        {6032, 0, "IDSC_COPY", "Script-Editor (F11)",
         "Kopiert das gewählte Script in die Ablage."},
        {6033, 0, "IDSC_PASTE", "Script-Editor (F11)",
         "Fügt die Ablage als Kopie ein. Sie läuft nicht automatisch."},
        {6034, 0, "IDSC_DUP", "Script-Editor (F11)",
         "Dupliziert das gewählte Script an Ort und Stelle."},
        {6035, 0, "IDSC_UP", "Script-Editor (F11)",
         "Schiebt das Script eine Position nach oben."},
        {6036, 0, "IDSC_DOWN", "Script-Editor (F11)",
         "Schiebt das Script eine Position nach unten."},
        {6010, 0, "IDSC_NAME", "Script-Editor (F11)",
         "Name des Scripts, wie er in der Liste und in Fehlermeldungen erscheint."},
        {6011, 0, "IDSC_CODE", "Script-Editor (F11)",
         "RGSS-Quelltext. Strg+Z wirkt hier auf den Text, nicht auf die Scriptliste."},
        {6017, 0, "IDSC_AUTOLOAD", "Script-Editor (F11)",
         "Startscript: läuft beim Spielstart von selbst, ohne dass es jemand aufruft."},
        {6018, 0, "IDSC_CHECK", "Script-Editor (F11)",
         "Prüft die Syntax und springt zur ersten Fehlerzeile."},
        {6012, 0, "IDSC_APPLY", "Script-Editor (F11)",
         "Übernimmt Name und Text in den Scriptbaum - noch nicht auf die Platte."},
        {6013, 0, "IDSC_SAVE", "Script-Editor (F11)",
         "Schreibt scripts.json (Strg+S)."},
        {6014, 0, "IDSC_RELOAD", "Script-Editor (F11)",
         "Liest scripts.json neu - ungespeicherte Änderungen gehen verloren."},
        {6024, 0, "IDSC_FIND", "Script-Editor (F11)",
         "Suchtext für Suchen und Ersetzen im angezeigten Script."},
        {6025, 0, "IDSC_FIND_NEXT", "Script-Editor (F11)",
         "Springt zum nächsten Treffer im angezeigten Script."},
        {6031, 0, "IDSC_FIND_ALL", "Script-Editor (F11)",
         "Sucht über alle Scripts und listet die Treffer mit Zeilennummer."},
        {6027, 0, "IDSC_REPLACE", "Script-Editor (F11)",
         "Ersetzungstext für Suchen und Ersetzen."},
        {6028, 0, "IDSC_REPLACE_ONE", "Script-Editor (F11)",
         "Ersetzt den aktuellen Treffer und springt weiter."},
        {6029, 0, "IDSC_REPLACE_ALL", "Script-Editor (F11)",
         "Ersetzt alle Treffer im angezeigten Script."},

        // ------------------------------------------------ Event-Editor (F6)
        {5001, 0, "IDEV_LIST", "Event-Editor (F6)",
         "Events der Karte. Die Auswahl bleibt beim Neuaufbau erhalten."},
        {5002, 0, "IDEV_NEW", "Event-Editor (F6)",
         "Legt ein neues Event an der Cursorstelle an."},
        {5003, 0, "IDEV_DEL", "Event-Editor (F6)",
         "Löscht das gewählte Event samt Befehlen."},
        {5004, 0, "IDEV_DUP", "Event-Editor (F6)",
         "Kopiert das Event mit allen Seiten und Befehlen."},
        {5014, 0, "IDEV_RADIUS", "Event-Editor (F6)",
         "Radius in Metern, in dem das Event anspricht oder sichtbar wird."},
        {5015, 0, "IDEV_TRIGGER", "Event-Editor (F6)",
         "Auslöser wie in XP: Aktionstaste, Berührung, automatisch oder parallel."},
        {5016, 0, "IDEV_APPLY_EV", "Event-Editor (F6)",
         "Übernimmt die Eventfelder in die Karte - ein Schritt im Verlauf."},
        {5020, 0, "IDEV_CMDS", "Event-Editor (F6)",
         "Befehlsliste der Seite. Doppelklick öffnet die Einstellungen des Befehls."},
        {5022, 0, "IDEV_INSERT", "Event-Editor (F6)",
         "Fügt einen Befehl aus der Liste daneben ein."},
        {5025, 0, "IDEV_UP", "Event-Editor (F6)",
         "Schiebt den gewählten Befehl nach oben."},
        {5026, 0, "IDEV_DOWN", "Event-Editor (F6)",
         "Schiebt den gewählten Befehl nach unten."},
        {5046, 0, "IDEV_PAGES", "Event-Editor (F6)",
         "Seiten des Events. Die erste Seite mit erfüllten Bedingungen gilt."},
        {5047, 0, "IDEV_NEWPAGE", "Event-Editor (F6)",
         "Fügt eine weitere Seite mit eigenen Bedingungen und Befehlen an."},

        // ------------------------------------------------ Tileset (F7)
        {4301, 0, "IDTS_LIST", "Tileset (F7)",
         "Texturen des Projekts. Die Auswahl gilt für Pinsel und Vorschau."},
        {4303, 0, "IDTS_TILE", "Tileset (F7)",
         "Kachelgröße in Metern - das Raster, in dem Boden gemalt wird."},
        {4304, 0, "IDTS_APPLY", "Tileset (F7)",
         "Übernimmt Kachelgröße und Textur in die Karte und damit in die 3D-Ansicht."},
        {4305, 0, "IDTS_SAVE", "Tileset (F7)",
         "Speichert die gewählte Textur als Projekt-Textur."},
        {4320, 0, "IDTS_GRID", "Tileset (F7)",
         "Tileset-Bild im Raster. Klick wählt eine Kachel."},
        {4322, 0, "IDTS_GRID_SIZE", "Tileset (F7)",
         "Kachelgröße des Bildes in Pixeln (32, 48 oder 64)."},
        {4323, 0, "IDTS_GRID_TAG", "Tileset (F7)",
         "Terrain-Tag der Kachel (0 bis 7). Die Engine liest daraus die Bodenart."},
        {4324, 0, "IDTS_GRID_SET", "Tileset (F7)",
         "Setzt den Terrain-Tag auf die gewählte Kachel."},
        {4326, 0, "IDTS_GRID_SAVE", "Tileset (F7)",
         "Schreibt Kachelgröße und Tags ins Projekt."},
        {4327, 0, "IDTS_BLEND", "Tileset (F7)",
         "Übergangsbreite in Metern: weiche Kanten zwischen zwei Bodenarten."},

        // ------------------------------------------------ Farben (B9)
        {8480, 0, "IDCLR_LIST", "Farben",
         "Farbplätze der 3D-Ansicht. Die Zeile nennt den Platz und den aktuellen Wert."},
        {8482, 0, "IDCLR_HEX", "Farben",
         "Farbe als #RRGGBB. Übernehmen prüft die Eingabe und zeigt sie sofort."},
        {8483, 0, "IDCLR_PICK", "Farben",
         "Öffnet den Windows-Farbwähler mit eigenen Farben."},
        {8484, 0, "IDCLR_APPLY", "Farben",
         "Übernimmt das Hex-Feld. Die Änderung ist sofort in der 3D-Ansicht zu sehen."},
        {8485, 0, "IDCLR_RESET", "Farben",
         "Setzt nur diesen Farbplatz auf den Standard zurück."},
        {8486, 0, "IDCLR_RESETALL", "Farben",
         "Setzt alle 14 Farben auf den Standard zurück."},
        {8487, 0, "IDCLR_SAVE", "Farben",
         "Merkt die Farben in editor_settings.json für die nächste Sitzung."},

        // ------------------------------------------------ Erste Schritte (B9)
        {8498, 0, "IDFR_GO", "Erste Schritte",
         "Öffnet die Projekt-Auswahl. Ohne Projekt gibt es keine Karte."},
        {8499, 1, "IDFR_GO", "Erste Schritte",
         "Legt eine neue Karte an - Größe, Name und Tileset."},
        {8500, 2, "IDFR_GO", "Erste Schritte",
         "Öffnet den Event-Editor der aktuellen Karte."},
        {8501, 3, "IDFR_GO", "Erste Schritte",
         "Startet einen Playtest mit den gewählten Optionen (F4)."},
        {8503, 0, "IDFR_HIDE", "Erste Schritte",
         "Zeigt dieses Fenster beim Start nicht mehr von selbst. Über Hilfe bleibt es erreichbar."},
        {8504, 0, "IDFR_REFRESH", "Erste Schritte",
         "Liest den Stand neu aus Projekt, Karten und Events."},

        // ------------------------------------------------ Verlauf (B9)
        {8470, 0, "IDUH_LIST", "Verlauf",
         "Oben steht, was Strg+Z als Nächstes zurücknimmt; darunter das Wiederholbare."},
        {8471, 0, "IDUH_JUMP", "Verlauf",
         "Führt genau so viele Schritte aus, wie die gewählte Zeile entfernt ist."},
        {8472, 0, "IDUH_REFRESH", "Verlauf",
         "Baut die Liste neu auf, wenn woanders gearbeitet wurde."},

        // ------------------------------------------------ Playtest-Optionen (B8)
        {8440, 0, "IDPT_MAP", "Playtest-Optionen",
         "Karte, mit der der Lauf startet. Leer heißt: Startkarte des Projekts."},
        {8441, 0, "IDPT_POS", "Playtest-Optionen",
         "Setzt die Startposition des Spielers auf die Felder daneben."},
        {8442, 0, "IDPT_X", "Playtest-Optionen",
         "X-Position des Spielerstarts in Metern."},
        {8443, 0, "IDPT_Z", "Playtest-Optionen",
         "Z-Position (Tiefe) des Spielerstarts in Metern."},
        {8444, 0, "IDPT_YAW_ON", "Playtest-Optionen",
         "Setzt die Blickrichtung beim Start auf den Winkel daneben."},
        {8445, 0, "IDPT_YAW", "Playtest-Optionen",
         "Blickrichtung in Grad. 0 schaut in die Standardrichtung."},
        {8446, 0, "IDPT_TITLE", "Playtest-Optionen",
         "Zeigt das Titelmenü. Aus heißt: direkt ins Spiel."},
        {8447, 0, "IDPT_DEBUG", "Playtest-Optionen",
         "Debug-Lauf: mehr Meldungen und Testhilfen der Engine."},
        {8448, 0, "IDPT_BATTLE", "Playtest-Optionen",
         "Kampf-Test: startet sofort einen Kampf gegen die gewählte Gruppe."},
        {8449, 0, "IDPT_TROOP", "Playtest-Optionen",
         "Gegnergruppe für den Kampf-Test (Nummer aus der Datenbank)."},
        {8450, 0, "IDPT_START", "Playtest-Optionen",
         "Startet den Lauf mit diesen Einstellungen."},
        {8451, 0, "IDPT_SAVE", "Playtest-Optionen",
         "Merkt die Einstellungen, ohne zu starten."},
    };
    return eintraege;
}

inline int tooltip_count() { return static_cast<int>(tooltip_catalog().size()); }

// Text zu einer Control-Kennung, nullptr wenn es keinen gibt.
inline const char* tooltip_text(int id) {
    for (const TooltipSpec& spec : tooltip_catalog())
        if (spec.id == id) return spec.text;
    return nullptr;
}

// Fenster/Gruppen in Katalogreihenfolge (für Übersicht und Tests).
inline std::vector<std::string> tooltip_areas() {
    std::vector<std::string> gruppen;
    for (const TooltipSpec& spec : tooltip_catalog()) {
        bool da = false;
        for (const std::string& g : gruppen) if (g == spec.area) { da = true; break; }
        if (!da) gruppen.emplace_back(spec.area);
    }
    return gruppen;
}

inline int tooltip_count_for_area(const std::string& area) {
    int n = 0;
    for (const TooltipSpec& spec : tooltip_catalog())
        if (area == spec.area) ++n;
    return n;
}

} // namespace rune::editor
