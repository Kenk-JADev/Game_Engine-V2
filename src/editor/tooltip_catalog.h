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
//  Die Fensterklasse gehört dazu, weil Kennungen nur JE FENSTER eindeutig sind:
//  8401 ist im Platzier-Dialog die Art und im Asset-Browser der Ordner. Ohne
//  die Klasse bekäme eines der beiden Fenster den Text des anderen.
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
    const char* area;       // Fenster, zu dem das Control gehört (Anzeige)
    const char* window_class;  // Win32-Klasse: Kennungen sind nur JE FENSTER eindeutig
    const char* text;       // was es tut, in einem bis zwei Sätzen
};

inline const std::vector<TooltipSpec>& tooltip_catalog() {
    static const std::vector<TooltipSpec> eintraege = {
        // ------------------------------------------------ Hauptfenster
        {3001, 0, "IDC_PREFAB_LIST", "Hauptfenster", "RuneEditorMain",
         "Vorlagen für den Setzen-Modus. Klick wählt, der nächste Klick in die 3D-Ansicht setzt."},
        {3004, 0, "IDC_BTN_ROTATE", "Hauptfenster", "RuneEditorMain",
         "Dreht die Auswahl um 90 Grad (R). Im Setzen-Modus dreht es die Vorschau."},
        {3010, 0, "IDC_OBJ_LIST", "Hauptfenster", "RuneEditorMain",
         "Objekte der Karte. Klick wählt, Entf löscht, die Felder rechts ändern es."},
        {3040, 0, "IDC_MARKER_LIST", "Hauptfenster", "RuneEditorMain",
         "Events und NPCs der Karte. Doppelklick öffnet den passenden Editor."},
        {3027, 0, "IDC_MAPTREE", "Hauptfenster", "RuneEditorMain",
         "Karten und Gruppen des Projekts. Rechtsklick: neue Karte, Gruppe, umbenennen, löschen."},
        {3011, 0, "IDC_ED_X", "Hauptfenster", "RuneEditorMain",
         "X-Position in Metern. Erst Übernehmen schreibt sie in die Karte."},
        {3012, 0, "IDC_ED_Z", "Hauptfenster", "RuneEditorMain",
         "Z-Position (Tiefe) in Metern. Erst Übernehmen schreibt sie in die Karte."},
        {3013, 0, "IDC_ED_ROT", "Hauptfenster", "RuneEditorMain",
         "Drehung um die Hochachse in Grad. 0 zeigt in die Standardrichtung."},
        {3023, 0, "IDC_ED_TEX", "Hauptfenster", "RuneEditorMain",
         "Textur des Objekts, relativ zum Texturordner des Projekts."},
        {3014, 0, "IDC_BTN_APPLY", "Hauptfenster", "RuneEditorMain",
         "Übernimmt die Felder in das gewählte Objekt - ein Schritt im Verlauf (Strg+Z)."},
        {3038, 0, "IDC_BTN_INSP_PLACEMENT", "Hauptfenster", "RuneEditorMain",
         "Öffnet NPCs, Schilder und Objekte (F5)."},
        {3039, 0, "IDC_BTN_INSP_EVENTS", "Hauptfenster", "RuneEditorMain",
         "Öffnet den Event-Editor (F6)."},
        {3042, 0, "IDC_BTN_ERROR", "Hauptfenster", "RuneEditorMain",
         "Fehler und Warnungen der Karte. Klick öffnet die Liste (F10)."},

        // ------------------------------------------------ Datenbank (F9)
        {8002, 0, "IDDB_TABS", "Datenbank (F9)", "RuneEditorDbDlg",
         "Bereiche wie in XP. Schalter und Variablen pflegen nur Namen zu Nummern."},
        {8001, 0, "IDDB_LIST", "Datenbank (F9)", "RuneEditorDbDlg",
         "Einträge des Bereichs. Rechtsklick bietet Neu, Kopieren und Löschen."},
        {8012, 0, "IDDB_GOLD", "Datenbank (F9)", "RuneEditorDbDlg",
         "Startgold einer neuen Spielrunde. Steht unabhängig vom gewählten Bereich."},
        {8050, 0, "IDDB_NEW", "Datenbank (F9)", "RuneEditorDbDlg",
         "Legt einen neuen Eintrag am Ende der Liste an."},
        {8051, 0, "IDDB_DEL", "Datenbank (F9)", "RuneEditorDbDlg",
         "Löscht den gewählten Eintrag samt Zusatzdaten. Strg+Z holt ihn zurück."},
        {8056, 0, "IDDB_MAX", "Datenbank (F9)", "RuneEditorDbDlg",
         "Setzt die Anzahl der Einträge (XP: Change Maximum). Weniger löscht die letzten."},
        {8052, 0, "IDDB_SAVE", "Datenbank (F9)", "RuneEditorDbDlg",
         "Schreibt database.json. Bis dahin gilt jede Änderung nur in diesem Fenster."},
        {8053, 0, "IDDB_RELOAD", "Datenbank (F9)", "RuneEditorDbDlg",
         "Liest database.json neu - ungespeicherte Änderungen gehen verloren."},
        {8082, 0, "IDDB_BIG", "Datenbank (F9)", "RuneEditorDbDlg",
         "Großes JSON-Feld, etwa die Befehle eines gemeinsamen Events. Wird beim Übernehmen geprüft."},

        // ------------------------------------------------ Script-Editor (F11)
        {6001, 0, "IDSC_LIST", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Reihenfolge der Scripts: sie bestimmt, was beim Start zuerst definiert wird. Ziehen hängt um."},
        {6002, 0, "IDSC_NEW", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Legt ein leeres Script nach der Auswahl an."},
        {6003, 0, "IDSC_DEL", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Löscht das gewählte Script. Strg+Z holt es zurück."},
        {6032, 0, "IDSC_COPY", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Kopiert das gewählte Script in die Ablage."},
        {6033, 0, "IDSC_PASTE", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Fügt die Ablage als Kopie ein. Sie läuft nicht automatisch."},
        {6034, 0, "IDSC_DUP", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Dupliziert das gewählte Script an Ort und Stelle."},
        {6035, 0, "IDSC_UP", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Schiebt das Script eine Position nach oben."},
        {6036, 0, "IDSC_DOWN", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Schiebt das Script eine Position nach unten."},
        {6010, 0, "IDSC_NAME", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Name des Scripts, wie er in der Liste und in Fehlermeldungen erscheint."},
        {6011, 0, "IDSC_CODE", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "RGSS-Quelltext. Strg+Leertaste vervollständigt Begriffe; Strg+Z wirkt hier auf den Text, nicht auf die Scriptliste."},
        {6017, 0, "IDSC_AUTOLOAD", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Startscript: läuft beim Spielstart von selbst, ohne dass es jemand aufruft."},
        {6018, 0, "IDSC_CHECK", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Prüft die Syntax und springt zur ersten Fehlerzeile."},
        {6012, 0, "IDSC_APPLY", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Übernimmt Name und Text in den Scriptbaum - noch nicht auf die Platte."},
        {6013, 0, "IDSC_SAVE", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Schreibt scripts.json (Strg+S)."},
        {6014, 0, "IDSC_RELOAD", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Liest scripts.json neu - ungespeicherte Änderungen gehen verloren."},
        {6024, 0, "IDSC_FIND", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Suchtext für Suchen und Ersetzen im angezeigten Script."},
        {6025, 0, "IDSC_FIND_NEXT", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Springt zum nächsten Treffer im angezeigten Script."},
        {6031, 0, "IDSC_FIND_ALL", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Sucht über alle Scripts und listet die Treffer mit Zeilennummer."},
        {6027, 0, "IDSC_REPLACE", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Ersetzungstext für Suchen und Ersetzen."},
        {6028, 0, "IDSC_REPLACE_ONE", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Ersetzt den aktuellen Treffer und springt weiter."},
        {6029, 0, "IDSC_REPLACE_ALL", "Script-Editor (F11)", "RuneEditorScriptDlg",
         "Ersetzt alle Treffer im angezeigten Script."},

        // ------------------------------------------------ Event-Editor (F6)
        {5001, 0, "IDEV_LIST", "Event-Editor (F6)", "RuneEditorEventDlg",
         "Events der Karte. Die Auswahl bleibt beim Neuaufbau erhalten."},
        {5002, 0, "IDEV_NEW", "Event-Editor (F6)", "RuneEditorEventDlg",
         "Legt ein neues Event an der Cursorstelle an."},
        {5003, 0, "IDEV_DEL", "Event-Editor (F6)", "RuneEditorEventDlg",
         "Löscht das gewählte Event samt Befehlen."},
        {5004, 0, "IDEV_DUP", "Event-Editor (F6)", "RuneEditorEventDlg",
         "Kopiert das Event mit allen Seiten und Befehlen."},
        {5014, 0, "IDEV_RADIUS", "Event-Editor (F6)", "RuneEditorEventDlg",
         "Radius in Metern, in dem das Event anspricht oder sichtbar wird."},
        {5015, 0, "IDEV_TRIGGER", "Event-Editor (F6)", "RuneEditorEventDlg",
         "Auslöser wie in XP: Aktionstaste, Berührung, automatisch oder parallel."},
        {5016, 0, "IDEV_APPLY_EV", "Event-Editor (F6)", "RuneEditorEventDlg",
         "Übernimmt die Eventfelder in die Karte - ein Schritt im Verlauf."},
        {5020, 0, "IDEV_CMDS", "Event-Editor (F6)", "RuneEditorEventDlg",
         "Befehlsliste der Seite. Doppelklick öffnet die Einstellungen des Befehls."},
        {5022, 0, "IDEV_INSERT", "Event-Editor (F6)", "RuneEditorEventDlg",
         "Fügt einen Befehl aus der Liste daneben ein."},
        {5025, 0, "IDEV_UP", "Event-Editor (F6)", "RuneEditorEventDlg",
         "Schiebt den gewählten Befehl nach oben."},
        {5026, 0, "IDEV_DOWN", "Event-Editor (F6)", "RuneEditorEventDlg",
         "Schiebt den gewählten Befehl nach unten."},
        {5046, 0, "IDEV_PAGES", "Event-Editor (F6)", "RuneEditorEventDlg",
         "Seiten des Events. Die erste Seite mit erfüllten Bedingungen gilt."},
        {5047, 0, "IDEV_NEWPAGE", "Event-Editor (F6)", "RuneEditorEventDlg",
         "Fügt eine weitere Seite mit eigenen Bedingungen und Befehlen an."},

        // ------------------------------------------------ Tileset (F7)
        {4301, 0, "IDTS_LIST", "Tileset (F7)", "RuneEditorTileDlg",
         "Texturen des Projekts. Die Auswahl gilt für Pinsel und Vorschau."},
        {4303, 0, "IDTS_TILE", "Tileset (F7)", "RuneEditorTileDlg",
         "Kachelgröße in Metern - das Raster, in dem Boden gemalt wird."},
        {4304, 0, "IDTS_APPLY", "Tileset (F7)", "RuneEditorTileDlg",
         "Übernimmt Kachelgröße und Textur in die Karte und damit in die 3D-Ansicht."},
        {4305, 0, "IDTS_SAVE", "Tileset (F7)", "RuneEditorTileDlg",
         "Speichert die gewählte Textur als Projekt-Textur."},
        {4320, 0, "IDTS_GRID", "Tileset (F7)", "RuneEditorTileDlg",
         "Tileset-Bild im Raster. Klick wählt eine Kachel."},
        {4322, 0, "IDTS_GRID_SIZE", "Tileset (F7)", "RuneEditorTileDlg",
         "Kachelgröße des Bildes in Pixeln (32, 48 oder 64)."},
        {4323, 0, "IDTS_GRID_TAG", "Tileset (F7)", "RuneEditorTileDlg",
         "Terrain-Tag der Kachel (0 bis 7). Die Engine liest daraus die Bodenart."},
        {4324, 0, "IDTS_GRID_SET", "Tileset (F7)", "RuneEditorTileDlg",
         "Setzt den Terrain-Tag auf die gewählte Kachel."},
        {4326, 0, "IDTS_GRID_SAVE", "Tileset (F7)", "RuneEditorTileDlg",
         "Schreibt Kachelgröße und Tags ins Projekt."},
        {4327, 0, "IDTS_BLEND", "Tileset (F7)", "RuneEditorTileDlg",
         "Übergangsbreite in Metern: weiche Kanten zwischen zwei Bodenarten."},

        // ------------------------------------------------ Farben (B9)
        {8480, 0, "IDCLR_LIST", "Farben", "RuneEditorColorsDlg",
         "Farbplätze der 3D-Ansicht. Die Zeile nennt den Platz und den aktuellen Wert."},
        {8482, 0, "IDCLR_HEX", "Farben", "RuneEditorColorsDlg",
         "Farbe als #RRGGBB. Übernehmen prüft die Eingabe und zeigt sie sofort."},
        {8483, 0, "IDCLR_PICK", "Farben", "RuneEditorColorsDlg",
         "Öffnet den Windows-Farbwähler mit eigenen Farben."},
        {8484, 0, "IDCLR_APPLY", "Farben", "RuneEditorColorsDlg",
         "Übernimmt das Hex-Feld. Die Änderung ist sofort in der 3D-Ansicht zu sehen."},
        {8485, 0, "IDCLR_RESET", "Farben", "RuneEditorColorsDlg",
         "Setzt nur diesen Farbplatz auf den Standard zurück."},
        {8486, 0, "IDCLR_RESETALL", "Farben", "RuneEditorColorsDlg",
         "Setzt alle 14 Farben auf den Standard zurück."},
        {8487, 0, "IDCLR_SAVE", "Farben", "RuneEditorColorsDlg",
         "Merkt die Farben in editor_settings.json für die nächste Sitzung."},

        // ------------------------------------------------ Erste Schritte (B9)
        {8498, 0, "IDFR_GO", "Erste Schritte", "RuneEditorFirstRunDlg",
         "Öffnet die Projekt-Auswahl. Ohne Projekt gibt es keine Karte."},
        {8499, 1, "IDFR_GO", "Erste Schritte", "RuneEditorFirstRunDlg",
         "Legt eine neue Karte an - Größe, Name und Tileset."},
        {8500, 2, "IDFR_GO", "Erste Schritte", "RuneEditorFirstRunDlg",
         "Öffnet den Event-Editor der aktuellen Karte."},
        {8501, 3, "IDFR_GO", "Erste Schritte", "RuneEditorFirstRunDlg",
         "Startet einen Playtest mit den gewählten Optionen (F4)."},
        {8503, 0, "IDFR_HIDE", "Erste Schritte", "RuneEditorFirstRunDlg",
         "Zeigt dieses Fenster beim Start nicht mehr von selbst. Über Hilfe bleibt es erreichbar."},
        {8504, 0, "IDFR_REFRESH", "Erste Schritte", "RuneEditorFirstRunDlg",
         "Liest den Stand neu aus Projekt, Karten und Events."},

        // ------------------------------------------------ Verlauf (B9)
        {8470, 0, "IDUH_LIST", "Verlauf", "RuneEditorUndoHistoryDlg",
         "Oben steht, was Strg+Z als Nächstes zurücknimmt; darunter das Wiederholbare."},
        {8471, 0, "IDUH_JUMP", "Verlauf", "RuneEditorUndoHistoryDlg",
         "Führt genau so viele Schritte aus, wie die gewählte Zeile entfernt ist."},
        {8472, 0, "IDUH_REFRESH", "Verlauf", "RuneEditorUndoHistoryDlg",
         "Baut die Liste neu auf, wenn woanders gearbeitet wurde."},

        // ------------------------------------------------ Playtest-Optionen (B8)
        {8440, 0, "IDPT_MAP", "Playtest-Optionen", "RuneEditorPlaytestOptionsDlg",
         "Karte, mit der der Lauf startet. Leer heißt: Startkarte des Projekts."},
        {8441, 0, "IDPT_POS", "Playtest-Optionen", "RuneEditorPlaytestOptionsDlg",
         "Setzt die Startposition des Spielers auf die Felder daneben."},
        {8442, 0, "IDPT_X", "Playtest-Optionen", "RuneEditorPlaytestOptionsDlg",
         "X-Position des Spielerstarts in Metern."},
        {8443, 0, "IDPT_Z", "Playtest-Optionen", "RuneEditorPlaytestOptionsDlg",
         "Z-Position (Tiefe) des Spielerstarts in Metern."},
        {8444, 0, "IDPT_YAW_ON", "Playtest-Optionen", "RuneEditorPlaytestOptionsDlg",
         "Setzt die Blickrichtung beim Start auf den Winkel daneben."},
        {8445, 0, "IDPT_YAW", "Playtest-Optionen", "RuneEditorPlaytestOptionsDlg",
         "Blickrichtung in Grad. 0 schaut in die Standardrichtung."},
        {8446, 0, "IDPT_TITLE", "Playtest-Optionen", "RuneEditorPlaytestOptionsDlg",
         "Zeigt das Titelmenü. Aus heißt: direkt ins Spiel."},
        {8447, 0, "IDPT_DEBUG", "Playtest-Optionen", "RuneEditorPlaytestOptionsDlg",
         "Debug-Lauf: mehr Meldungen und Testhilfen der Engine."},
        {8448, 0, "IDPT_BATTLE", "Playtest-Optionen", "RuneEditorPlaytestOptionsDlg",
         "Kampf-Test: startet sofort einen Kampf gegen die gewählte Gruppe."},
        {8449, 0, "IDPT_TROOP", "Playtest-Optionen", "RuneEditorPlaytestOptionsDlg",
         "Gegnergruppe für den Kampf-Test (Nummer aus der Datenbank)."},
        {8450, 0, "IDPT_START", "Playtest-Optionen", "RuneEditorPlaytestOptionsDlg",
         "Startet den Lauf mit diesen Einstellungen."},
        {8451, 0, "IDPT_SAVE", "Playtest-Optionen", "RuneEditorPlaytestOptionsDlg",
         "Merkt die Einstellungen, ohne zu starten."},

        // ------------------------------------------------ Karten-Eigenschaften (F2)
        {4132, 0, "IDLG_TABS", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Reiter der Karten-Eigenschaften: Karte, Himmel, Musik, Begegnungen."},
        {4102, 0, "IDLG_NAME", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Name der Karte, wie er im Kartenbaum erscheint."},
        {4103, 0, "IDLG_WIDTH", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Breite der Karte in Metern. Die Karte bleibt rechteckig."},
        {4104, 0, "IDLG_HEIGHT", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Tiefe der Karte in Metern."},
        {4105, 0, "IDLG_BERGE", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Berge: Gelände-Rauschen an oder aus. Aus heißt ebener Boden."},
        {4106, 0, "IDLG_SEED", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Startwert des Zufalls. Derselbe Wert ergibt dasselbe Gelände."},
        {4107, 0, "IDLG_AMP", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Amplitude des Rauschens in Metern - wie hoch die Berge werden."},
        {4108, 0, "IDLG_FOG", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Distanznebel an oder aus. Die Weite steht im Feld daneben."},
        {4113, 0, "IDLG_WTYPE", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Wetterart der Karte (Regen, Schnee, Sturm ...)."},
        {4114, 0, "IDLG_WINT", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Stärke des Wetters. 0 heißt: Wetterart ohne Wirkung."},
        {4115, 0, "IDLG_BLOCKED", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Blockzonen: eine Zeile je Rechteck (x, z, Breite, Tiefe) in Metern."},
        {4116, 0, "IDLG_ENC_STEPS", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Mittlere Schrittzahl bis zum Zufallskampf. 0 schaltet Begegnungen aus."},
        {4117, 0, "IDLG_ENC_TROOPS", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Eine Truppen-ID pro Zeile - daraus würfelt die Karte die Gegnergruppe."},
        {4124, 0, "IDLG_BGM_NAME", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Musik der Karte (Datei im Projekt). Leer lässt die bisherige laufen."},
        {4100, 0, "IDLG_OK", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Übernimmt die Eigenschaften in die offene Karte."},
        {4101, 0, "IDLG_CANCEL", "Karten-Eigenschaften (F2)", "RuneEditorDlg",
         "Verwirft die Eingaben und schließt das Fenster."},

        // ------------------------------------------------ Neue Karte
        {4102, 0, "IDLG_NAME", "Neue Karte", "RuneEditorDlgNew",
         "Name der neuen Karte. Er wird zum Dateinamen in maps/."},
        {4103, 0, "IDLG_WIDTH", "Neue Karte", "RuneEditorDlgNew",
         "Breite der neuen Karte in Metern."},
        {4104, 0, "IDLG_HEIGHT", "Neue Karte", "RuneEditorDlgNew",
         "Tiefe der neuen Karte in Metern."},
        {4105, 0, "IDLG_BERGE", "Neue Karte", "RuneEditorDlgNew",
         "Berge: Gelände-Rauschen gleich beim Anlegen einschalten."},
        {4100, 0, "IDLG_OK", "Neue Karte", "RuneEditorDlgNew",
         "Legt die Karte an und öffnet sie im Editor."},
        {4101, 0, "IDLG_CANCEL", "Neue Karte", "RuneEditorDlgNew",
         "Legt keine Karte an."},

        // ------------------------------------------------ Materialbase (F3)
        {7001, 0, "IDMA_LIST", "Materialbase (F3)", "RuneEditorMatDlg",
         "Texturen des Projekts. Die Auswahl gilt für Import und Löschen."},
        {7002, 0, "IDMA_IMPORT", "Materialbase (F3)", "RuneEditorMatDlg",
         "Importiert PNG oder BMP ins Projekt. Vorhandene Dateien bleiben unangetastet."},
        {7003, 0, "IDMA_DEL", "Materialbase (F3)", "RuneEditorMatDlg",
         "Löscht die gewählte Projekt-Textur."},
        {7004, 0, "IDMA_APPLY", "Materialbase (F3)", "RuneEditorMatDlg",
         "Übernimmt die gewählte Textur als Boden der Karte."},
        {7005, 0, "IDMA_CLEAR", "Materialbase (F3)", "RuneEditorMatDlg",
         "Nimmt die Textur aus der Karte heraus."},
        {7010, 0, "IDMA_TILE", "Materialbase (F3)", "RuneEditorMatDlg",
         "Kachelgröße in Metern - das Raster beim Bodenmalen."},
        {7011, 0, "IDMA_TILESET", "Materialbase (F3)", "RuneEditorMatDlg",
         "Tileset-Bild der Karte. Der Tileset-Editor (F7) pflegt die Kacheln."},

        // ------------------------------------------------ Platzieren (F5)
        {8401, 0, "IDPL_KIND", "Platzieren (F5)", "RuneEditorPlacementDlg",
         "Art des Markers: NPC, Schild oder Objekt. Die Felder darunter passen sich an."},
        {8402, 0, "IDPL_LIST", "Platzieren (F5)", "RuneEditorPlacementDlg",
         "Marker dieser Art. Die 3D-Ansicht zeigt den gewählten an."},
        {8403, 0, "IDPL_NEW", "Platzieren (F5)", "RuneEditorPlacementDlg",
         "Legt einen neuen Marker an der Cursorstelle an."},
        {8404, 0, "IDPL_DEL", "Platzieren (F5)", "RuneEditorPlacementDlg",
         "Löscht den gewählten Marker."},
        {8415, 0, "IDPL_SPEED", "Platzieren (F5)", "RuneEditorPlacementDlg",
         "Gehtempo des NPCs in Metern je Sekunde."},
        {8416, 0, "IDPL_RADIUS", "Platzieren (F5)", "RuneEditorPlacementDlg",
         "Radius in Metern, in dem der Marker anspricht."},
        {8418, 0, "IDPL_PATH", "Platzieren (F5)", "RuneEditorPlacementDlg",
         "Laufweg des NPCs: eine Position pro Zeile. Leer heißt: stehen bleiben."},
        {8419, 0, "IDPL_TEXT", "Platzieren (F5)", "RuneEditorPlacementDlg",
         "Text des Schildes. Zeilenumbrüche bleiben erhalten."},
        {8420, 0, "IDPL_APPLY", "Platzieren (F5)", "RuneEditorPlacementDlg",
         "Übernimmt die Felder in den Marker - ein Schritt im Verlauf."},
        {8426, 0, "IDPL_MATERIAL", "Platzieren (F5)", "RuneEditorPlacementDlg",
         "Eigene Grafik oder Material des Objekt-Typs."},
        {8428, 0, "IDPL_NEWTYPE", "Platzieren (F5)", "RuneEditorPlacementDlg",
         "Legt einen eigenen Objekt-Typ mit Namen und Grafik an."},

        // ------------------------------------------------ Projekt wählen
        {4201, 0, "IDPR_LIST", "Projekt wählen", "RuneEditorProjectDlg",
         "Gefundene Projekte und die zuletzt geöffneten (acht Einträge)."},
        {4202, 0, "IDPR_NEW", "Projekt wählen", "RuneEditorProjectDlg",
         "Legt ein neues Projektverzeichnis an."},
        {4203, 0, "IDPR_OPEN", "Projekt wählen", "RuneEditorProjectDlg",
         "Öffnet das gewählte Projekt."},
        {4204, 0, "IDPR_CREATE", "Projekt wählen", "RuneEditorProjectDlg",
         "Erzeugt die Grundstruktur (game/, maps/, data/) im gewählten Ordner."},

        // ------------------------------------------------ Sound-Test (F8)
        {8101, 0, "IDSND_LIST", "Sound-Test (F8)", "RuneEditorSoundDlg",
         "Sounddateien des Projekts. Doppelklick spielt die gewählte ab."},
        {8102, 0, "IDSND_PLAY", "Sound-Test (F8)", "RuneEditorSoundDlg",
         "Spielt die gewählte Datei mit der eingestellten Lautstärke und Tonhöhe."},
        {8103, 0, "IDSND_LOOP", "Sound-Test (F8)", "RuneEditorSoundDlg",
         "Musik als Dauerschleife - so klingt sie auch im Spiel."},
        {8104, 0, "IDSND_STOP", "Sound-Test (F8)", "RuneEditorSoundDlg",
         "Hält die Wiedergabe an."},
        {8105, 0, "IDSND_VOL", "Sound-Test (F8)", "RuneEditorSoundDlg",
         "Lautstärke in Prozent, wie im Event-Befehl."},

        // ------------------------------------------------ Probleme (F10)
        {5301, 0, "IDPB_LIST", "Probleme (F10)", "RuneEditorProblemsDlg",
         "Fehler und Warnungen. Doppelklick springt zur betroffenen Stelle."},
        {5302, 0, "IDPB_SCAN", "Probleme (F10)", "RuneEditorProblemsDlg",
         "Prüft die Karte neu - nach Änderungen woanders."},
        {5305, 0, "IDPB_FILTER", "Probleme (F10)", "RuneEditorProblemsDlg",
         "Blendet nach Schwere: alles, nur Fehler oder nur Warnungen."},
        {5306, 0, "IDPB_REGELN", "Probleme (F10)", "RuneEditorProblemsDlg",
         "Zeigt, welche Regeln geprüft werden und was sie bedeuten."},

        // ------------------------------------------------ Log-Ansicht
        {5311, 0, "IDLOG_LIST", "Log-Ansicht", "RuneEditorLogDlg",
         "Die letzten Meldungen von Editor und Spiel, neueste unten."},
        {5312, 0, "IDLOG_REFRESH", "Log-Ansicht", "RuneEditorLogDlg",
         "Liest die Meldungen neu ein."},
        {5315, 0, "IDLOG_FILTER", "Log-Ansicht", "RuneEditorLogDlg",
         "Filtert nach Schwere: Info, Warnung, Fehler."},

        // ------------------------------------------------ Playtest-Status
        {8121, 0, "IDPLAY_STOP", "Playtest-Status", "RuneEditorPlaytestDlg",
         "Beendet den laufenden Spielprozess und gibt den Editor wieder frei."},

        // ------------------------------------------------ Befehl wählen
        {8200, 0, "IDEC_TABS", "Befehl wählen", "RuneEditorEcDlg",
         "Befehlsgruppen wie in XP. Jede Gruppe listet ihre Befehle."},
        {8310, 0, "IDEC_OK", "Befehl wählen", "RuneEditorEcDlg",
         "Fügt den gewählten Befehl an der markierten Stelle ein."},
        {8311, 0, "IDEC_CANCEL", "Befehl wählen", "RuneEditorEcDlg",
         "Fügt nichts ein."},

        // ------------------------------------------------ Befehl einstellen
        {8540, 0, "IDECS_LIST_ADD", "Befehl einstellen", "RuneEditorCmdSettings",
         "Fügt der Liste eine Zeile hinzu (etwa eine Antwortmöglichkeit)."},
        {8541, 0, "IDECS_LIST_SET", "Befehl einstellen", "RuneEditorCmdSettings",
         "Übernimmt den Text der gewählten Zeile."},
        {8542, 0, "IDECS_LIST_DEL", "Befehl einstellen", "RuneEditorCmdSettings",
         "Löscht die gewählte Zeile."},
        {8543, 0, "IDECS_LIST_UP", "Befehl einstellen", "RuneEditorCmdSettings",
         "Schiebt die Zeile nach oben - die Reihenfolge gilt im Spiel."},
        {8544, 0, "IDECS_LIST_DOWN", "Befehl einstellen", "RuneEditorCmdSettings",
         "Schiebt die Zeile nach unten."},
        {8600, 0, "IDECS_OK", "Befehl einstellen", "RuneEditorCmdSettings",
         "Prüft die Eingaben und übernimmt den Befehl."},
        {8601, 0, "IDECS_CANCEL", "Befehl einstellen", "RuneEditorCmdSettings",
         "Verwirft die Änderungen am Befehl."},

        // ------------------------------------------------ Grafik-Browser
        {8420, 0, "IDGB_LIST", "Grafik-Browser", "RuneEditorGraphicDlg",
         "Bilder der gewählten Sammlung. Doppelklick übernimmt die Datei."},
        {8421, 0, "IDGB_COLLECTION", "Grafik-Browser", "RuneEditorGraphicDlg",
         "Sammlung (Gesichter, Tilesets, Bilder ...). Sie bestimmt den Ordner."},
        {8425, 0, "IDGB_UP", "Grafik-Browser", "RuneEditorGraphicDlg",
         "Geht einen Ordner höher."},
        {8426, 0, "IDGB_NEWFOLDER", "Grafik-Browser", "RuneEditorGraphicDlg",
         "Legt einen Unterordner in der Sammlung an."},
        {8427, 0, "IDGB_IMPORT", "Grafik-Browser", "RuneEditorGraphicDlg",
         "Importiert ein Bild. Eine vorhandene Datei wird nie überschrieben."},
        {8428, 0, "IDGB_OK", "Grafik-Browser", "RuneEditorGraphicDlg",
         "Übernimmt den projektrelativen Pfad ins Feld."},

        // ------------------------------------------------ Asset-Browser
        {8400, 0, "IDEAB_LIST", "Asset-Browser", "RuneEditorAssetDlg",
         "Dateien des Ordners. Doppelklick übernimmt den Pfad."},
        {8401, 0, "IDEAB_DIR", "Asset-Browser", "RuneEditorAssetDlg",
         "Ordner innerhalb der Sammlung."},
        {8402, 0, "IDEAB_BROWSE", "Asset-Browser", "RuneEditorAssetDlg",
         "Wählt einen Ordner außerhalb des Projekts zum Import."},
        {8403, 0, "IDEAB_OK", "Asset-Browser", "RuneEditorAssetDlg",
         "Übernimmt den projektrelativen Pfad - genau der Wert, den ein Befehl erwartet."},

        // ------------------------------------------------ Script-Suche
        {6101, 0, "IDSR_LIST", "Script-Suche", "RuneEditorScriptSearch",
         "Treffer über alle Scripts, mit Scriptname und Zeilennummer."},
        {6103, 0, "IDSR_JUMP", "Script-Suche", "RuneEditorScriptSearch",
         "Öffnet das Script an der gewählten Zeile."},
        {6105, 0, "IDSR_REPLACE", "Script-Suche", "RuneEditorScriptSearch",
         "Ersetzt in allen Scripts - mit Rückfrage, denn es trifft viele Stellen."},
        {6106, 0, "IDSR_CASE", "Script-Suche", "RuneEditorScriptSearch",
         "Groß- und Kleinschreibung beachten. Gilt für Suche und Ersetzen."},

        // ------------------------------------------------ Script-Fehler
        {6151, 0, "IDBT_LIST", "Script-Fehler", "RuneEditorScriptBacktrace",
         "Aufrufkette des Fehlers: Script und Zeile, oberster Eintrag zuerst."},
        {6152, 0, "IDBT_JUMP", "Script-Fehler", "RuneEditorScriptBacktrace",
         "Öffnet das betroffene Script an der Zeile im Editor."},
    };
    return eintraege;
}

inline int tooltip_count() { return static_cast<int>(tooltip_catalog().size()); }

// Text zu einer Control-Kennung IN einem Fenster. nullptr, wenn es keinen
// gibt - dieselbe Zahl bedeutet in einem anderen Fenster etwas anderes.
inline const char* tooltip_text(const std::string& window_class, int id) {
    for (const TooltipSpec& spec : tooltip_catalog())
        if (spec.id == id && window_class == spec.window_class) return spec.text;
    return nullptr;
}

// Klassen, die Tooltips haben (Reihenfolge des Katalogs).
inline std::vector<std::string> tooltip_window_classes() {
    std::vector<std::string> klassen;
    for (const TooltipSpec& spec : tooltip_catalog()) {
        bool da = false;
        for (const std::string& k : klassen) if (k == spec.window_class) { da = true; break; }
        if (!da) klassen.emplace_back(spec.window_class);
    }
    return klassen;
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
