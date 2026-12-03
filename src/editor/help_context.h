#pragma once
// ============================================================================
//  B9: Kontexthilfe - F1 erklärt das Fenster, das gerade vorne ist.
//
//  Bisher öffnete F1 immer denselben langen Text. Wer in der Datenbank stand,
//  musste darin erst die Datenbank suchen. Hier steht je Fenster ein eigener
//  Abschnitt; die Win32-Schicht ordnet ihn über den Klassennamen des Fensters
//  zu (help_context_for_window in help_dialog_win.h).
//
//  Der Katalog ist die eine Quelle: das Hilfe-Fenster zeigt ihn als Reiter
//  "Dialoge", F1 springt direkt zur passenden Zeile.
//
//  Vertrag (tools/help_context_test.cpp): jede im Editor registrierte
//  Fensterklasse hat einen Eintrag - außer den reinen Hilfsklassen unten.
//  Wer einen neuen Dialog baut, bekommt den Hinweis vom Test, nicht vom Nutzer.
//
//  Eingebunden auf Dateiebene (eigener Namespace).
// ============================================================================

#include <string>
#include <vector>

namespace rune::editor {

struct HelpContextSpec {
    const char* key;           // stabiler Schlüssel (Einstellungen, Tests)
    const char* window_class;  // Win32-Klassenname des Fensters
    const char* title;         // Überschrift in der Liste
    const char* text;          // Erklärung, mehrzeilig (LF)
};

// Reihenfolge = Reihenfolge in der Liste. Platz 0 ist das Hauptfenster: F1
// bleibt dort beim allgemeinen Text (Reiter "Bedienung"), alle anderen
// Fenster springen auf ihren Abschnitt.
inline const std::vector<HelpContextSpec>& help_context_specs() {
    static const std::vector<HelpContextSpec> eintraege = {
        {"main", "RuneEditorMain", "Hauptfenster (3D-Ansicht)",
         "Links die Vorlagen und der Kartenbaum, rechts die gewählten Objekte und\n"
         "Marker. In der Mitte die Karte: rechte Maustaste halten und ziehen schaut\n"
         "sich um, W/A/S/D fährt, Mausrad zoomt.\n"
         "Die Werkzeugleiste wählt Modus (Gelände, Objekte, Events), Werkzeug und\n"
         "Zeichenform. Boden und Höhe werden gemalt, Objekte gesetzt oder gezogen.\n"
         "Rechtsklick auf freiem Boden in der Ereignisebene bietet Vorlagen für\n"
         "Text-NPC, Truhe, Tür und Schalter. Sie lassen sich danach in F6 ändern.\n"
         "Jede Änderung ist ein benannter Schritt im Verlauf (Ansicht -> Verlauf)."},
        {"map_props", "RuneEditorDlg", "Karten-Eigenschaften (F2)",
         "Name, Größe, Tileset, Musik und Startverhalten der Karte. Breite und Tiefe\n"
         "stehen in Metern; die Karte bleibt rechteckig.\n"
         "Übernehmen schreibt in die offene Karte, nicht sofort auf die Platte -\n"
         "erst Speichern (Strg+S) legt die Datei ab."},
        {"map_new", "RuneEditorDlgNew", "Neue Karte",
         "Legt eine Karte im Projekt an: Name, Größe und Bodentextur. Der Name wird\n"
         "zum Dateinamen in maps/ - Umlaute sind erlaubt, Doppelpunkte nicht.\n"
         "Die neue Karte erscheint im Kartenbaum und wird sofort geöffnet."},
        {"events", "RuneEditorEventDlg", "Event-Editor (F6)",
         "Links die Events der Karte, daneben die Seiten, rechts die Befehle.\n"
         "Eine Seite gilt, wenn ihre Bedingungen erfüllt sind; die erste passende\n"
         "gewinnt - wie in RPG Maker XP.\n"
         "Der Auslöser bestimmt, wann die Befehle laufen: Aktionstaste, Berührung,\n"
         "automatisch oder parallel. Doppelklick auf einen Befehl öffnet seine\n"
         "Einstellungen. Übernehmen schreibt in die Karte.\n"
         "Neue Truhen, Türen und Schalter aus dem Karten-Kontextmenü enthalten\n"
         "bereits das XP-Muster: Aktion, Self-Switch A und bedingte zweite Seite."},
        {"database", "RuneEditorDbDlg", "Datenbank (F9)",
         "Helden, Klassen, Fertigkeiten, Items, Waffen, Rüstungen, Gegner, Gruppen,\n"
         "Zustände, Animationen, Tilesets und System - dazu Schalter und Variablen.\n"
         "Schalter und Variablen pflegen nur den Namen einer Nummer (1 bis 999).\n"
         "Das Startgold steht unabhängig vom Bereich. Strg+Z nimmt Änderungen\n"
         "zurück, auch die Namen der Register; in einem Eingabefeld bleibt Strg+Z\n"
         "das Undo des Feldes. Erst Speichern schreibt database.json."},
        {"scripts", "RuneEditorScriptDlg", "Script-Editor (F11)",
         "Die RGSS-Scripts des Projekts (scripts.json). Die Reihenfolge bestimmt,\n"
         "was beim Start zuerst definiert wird; ziehen oder die Pfeile hängen um.\n"
         "Ein Haken macht ein Script zum Startscript - es läuft von selbst.\n"
         "Die XP-Standardtexte liegen als xp_default darin und lassen sich hier\n"
         "ändern. Strg+Z stellt Listenoperationen zurück, im Codefeld wirkt es auf\n"
         "den Text. Speichern (Strg+S) schreibt die Datei."},
        {"tileset", "RuneEditorTileDlg", "Tileset (F7)",
         "Links die Texturen des Projekts, rechts die Bodenflächen (Splats).\n"
         "Die Kachelgröße bestimmt das Raster beim Malen; Übernehmen schreibt sie\n"
         "in die Karte.\n"
         "Im Rasterbild lässt sich jeder Kachel ein Terrain-Tag (0 bis 7) geben -\n"
         "daraus liest die Engine die Bodenart. Die Übergangsbreite macht weiche\n"
         "Kanten zwischen zwei Bodenarten."},
        {"materials", "RuneEditorMatDlg", "Materialbase (F3)",
         "Zeigt die Dateien des Projekts: Texturen, Bilder, Sounds, Scripts. Fehlende\n"
         "Dateien werden gemeldet, bevor der Playtest darüber stolpert.\n"
         "Änderungen an Dateien laufen über dieselbe sichere Speicherung wie Karten\n"
         "(Original bleibt erhalten, bis die neue Datei vollständig ist)."},
        {"placement", "RuneEditorPlacementDlg", "NPCs, Schilder und Objekte (F5)",
         "Setzt und pflegt Marker: NPCs mit Laufweg, Schilder (Pfosten und Tafel)\n"
         "und freie Objekte. Position und Drehung stehen in Metern und Grad.\n"
         "Die Vorschau in der 3D-Ansicht folgt der Auswahl; ein Klick in die Karte\n"
         "setzt den Marker an die Cursorstelle."},
        {"project", "RuneEditorProjectDlg", "Projekt wählen",
         "Öffnet ein Projektverzeichnis. Ein Projekt braucht game/ und maps/;\n"
         "data/database.json und scripts.json sind optional und gelten sonst als leer.\n"
         "Zuletzt geöffnete Projekte stehen in der Liste (acht Einträge)."},
        {"sound", "RuneEditorSoundDlg", "Sound-Test (F8)",
         "Spielt eine Sounddatei des Projekts probehalber ab - mit Lautstärke und\n"
         "Tonhöhe (Pitch), wie sie auch im Event-Befehl stehen.\n"
         "So lässt sich prüfen, ob eine Datei lesbar ist, bevor ein Event sie nutzt."},
        {"playtest", "RuneEditorPlaytestDlg", "Playtest-Status",
         "Zeigt den laufenden Spielprozess: Startzeit, Karte und Optionen. Beenden\n"
         "schließt das Spiel sauber.\n"
         "Meldungen des Laufs stehen zusätzlich in der Log-Ansicht."},
        {"playtest_options", "RuneEditorPlaytestOptionsDlg", "Playtest-Optionen (Umschalt+F4)",
         "Wählt die Karte für den Lauf, setzt Startposition und Blickrichtung und\n"
         "schaltet Titelmenü, Debug und Kampf-Test.\n"
         "F4 startet sofort mit den gemerkten Einstellungen, Umschalt+F4 öffnet\n"
         "dieses Fenster. Die Engine liest die Werte beim Start aus der Umgebung -\n"
         "ohne Editor startet sie unverändert."},
        {"problems", "RuneEditorProblemsDlg", "Probleme (F10)",
         "Fehler und Warnungen der Karte: fehlende Texturen, doppelte Kennungen,\n"
         "unbrauchbare Befehle. Doppelklick springt zur betroffenen Stelle.\n"
         "Ein Fehler blockiert den Playtest nicht immer - eine Warnung nie."},
        {"log", "RuneEditorLogDlg", "Log-Ansicht",
         "Die letzten Meldungen von Editor und Spiel, nach Schwere filterbar.\n"
         "Die Datei liegt in log/engine.log; hier steht derselbe Text zum Mitlesen,\n"
         "ohne den Editor zu verlassen."},
        {"command_pick", "RuneEditorEcDlg", "Event-Befehl wählen",
         "Die Befehlsliste wie in XP, nach Gruppen gegliedert. Suche filtert nach\n"
         "Name und Wirkung.\n"
         "Doppelklick oder Einfügen übernimmt den Befehl an die gewählte Stelle der\n"
         "Befehlsliste."},
        {"command_settings", "RuneEditorCmdSettings", "Befehl einstellen",
         "Die Felder des gewählten Befehls: Text, Zahlen, Schalter, Variablen und\n"
         "Dateien. Auswahlfelder bieten nur gültige Werte an.\n"
         "Übernehmen prüft die Eingaben; ungültiges wird gemeldet statt still\n"
         "abgeschnitten."},
        {"assets", "RuneEditorAssetDlg", "Asset-Browser",
         "Wählt eine Datei aus dem Projekt (Texturen, Bilder, Sounds) mit Vorschau.\n"
         "Angezeigt wird der projektrelative Pfad - genau der Wert, den ein Befehl\n"
         "oder ein Feld erwartet."},
        {"graphics", "RuneEditorGraphicDlg", "Grafik-Browser",
         "Wählt ein Bild für Event-Grafik, Gesicht oder Tileset. Die Vorschau zeigt\n"
         "die echte Datei, nicht ein Symbol.\n"
         "Fehlt die Datei, bleibt der bisherige Wert stehen."},
        {"script_search", "RuneEditorScriptSearch", "Suche über alle Scripts",
         "Trefferliste der Suche über den ganzen Scriptbaum - mit Scriptname und\n"
         "Zeilennummer. Doppelklick öffnet das Script an der Stelle.\n"
         "Ersetzen wirkt nur im angezeigten Script, nicht über die ganze Liste."},
        {"script_backtrace", "RuneEditorScriptBacktrace", "Script-Fehler",
         "Zeigt die Fehlermeldung des Spiels mit Aufrufkette (Script und Zeile).\n"
         "Doppelklick öffnet das betroffene Script im Editor - der Editor bleibt\n"
         "dabei bedienbar."},
        {"help", "RuneEditorHelpDlg", "Hilfe (F1)",
         "Drei Reiter: Bedienung (der allgemeine Text), Tastenkürzel (mit Suche) und\n"
         "Dialoge (diese Erklärungen).\n"
         "F1 öffnet das Fenster passend zum Fenster, das vorne ist; Umschalt+F1\n"
         "springt direkt zu den Kürzeln."},
        {"undo_history", "RuneEditorUndoHistoryDlg", "Verlauf (Strg+Umschalt+H)",
         "Zeigt die benannten Schritte der Karte: oben, was Strg+Z als Nächstes\n"
         "zurücknimmt, darunter das Wiederholbare.\n"
         "Doppelklick oder Bis hierhin führt genau so viele Schritte aus, wie die\n"
         "Zeile entfernt ist. Datenbank und Script-Editor haben eigene Verläufe."},
        {"colors", "RuneEditorColorsDlg", "Farben der 3D-Marker",
         "Vierzehn Farbplätze: NPC und Laufweg, Schild, Eventpunkt, Auswahlring,\n"
         "Spielerstart, Setz-Vorschau, Pinsel, Radierer, Berg, Senke, Blockzone und\n"
         "Raster.\n"
         "Das Fenster ist moduslos - jede Übernahme ist sofort im Bild zu sehen.\n"
         "Speichern merkt nur die Abweichungen in editor_settings.json."},
        {"first_run", "RuneEditorFirstRunDlg", "Erste Schritte",
         "Vier Schritte: Projekt anlegen, erste Karte, erstes Event, Playtest.\n"
         "Die Häkchen kommen aus den echten Daten, nicht aus Klicks - wer den Schritt\n"
         "ohne dieses Fenster erledigt hat, sieht ihn trotzdem als erledigt.\n"
         "Nicht mehr von selbst anzeigen stellt das automatische Öffnen ab; über\n"
         "Hilfe -> Erste Schritte bleibt es erreichbar."},
    };
    return eintraege;
}

inline int help_context_count() { return static_cast<int>(help_context_specs().size()); }

inline bool help_context_index_valid(int index) {
    return index >= 0 && index < help_context_count();
}

inline int help_context_index_for_class(const std::string& window_class) {
    const auto& specs = help_context_specs();
    for (int i = 0; i < static_cast<int>(specs.size()); ++i)
        if (window_class == specs[static_cast<size_t>(i)].window_class) return i;
    return -1;
}

inline int help_context_index_for_key(const std::string& key) {
    const auto& specs = help_context_specs();
    for (int i = 0; i < static_cast<int>(specs.size()); ++i)
        if (key == specs[static_cast<size_t>(i)].key) return i;
    return -1;
}

// Reine Hilfsfenster ohne eigene Bedienung: Scroll-Panels, der Zeilenrand des
// Script-Editors und die 3D-Ansicht. Sie brauchen keinen eigenen Abschnitt.
inline bool help_context_is_helper_class(const std::string& window_class) {
    return window_class == "RuneEditorScrollPanel" ||
           window_class == "RuneEditorScriptGutter" ||
           window_class == "RuneEditorView";
}

// Text der rechten Seite: Überschrift, Erklärung, Hinweis auf die anderen Reiter.
inline std::string help_context_page_text(int index) {
    if (!help_context_index_valid(index)) return std::string();
    const HelpContextSpec& spec = help_context_specs()[static_cast<size_t>(index)];
    return std::string(spec.title) + "\n\n" + spec.text +
           "\n\nWeitere Hilfe: Reiter \"Bedienung\" für den Überblick, "
           "\"Tastenkürzel\" für alle Tasten (Umschalt+F1).";
}

inline std::vector<std::string> help_context_titles() {
    std::vector<std::string> titel;
    titel.reserve(help_context_specs().size());
    for (const HelpContextSpec& spec : help_context_specs()) titel.emplace_back(spec.title);
    return titel;
}

} // namespace rune::editor
