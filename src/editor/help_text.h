#pragma once
// ============================================================================
//  B9: Der Bedienungstext zu F1.
//
//  Stand bisher als Wide-Literal in einem MessageBox-Aufruf in editor_main.cpp.
//  Jetzt portabel und damit prüfbar: tools/shortcut_catalog_test.cpp stellt
//  sicher, dass der Text die wichtigsten Kürzel nennt und keine Zeile zu lang
//  für das Fenster wird. Wortlaut unverändert übernommen.
//
//  Die Win32-Schicht wandelt \n beim Anzeigen in \r\n (Edit-Control).
// ============================================================================

namespace rune::editor {

inline const char* help_usage_text() {
    return R"HELP(Maus (rechts halten): Umsehen (Draufsicht: Karte schieben)
W/A/S/D: Bewegen    Q/E: Runter/Hoch (Draufsicht: Zoom)
Mausrad: Zoom    Shift+Rad: Höhe    Shift: schnell
Strg+0: orthografische Draufsicht    F: Auswahl zentrieren
Strg+D: Objekt um eine Rasterzelle duplizieren

Linksklick: Setzen (im Setzen-Modus) / Auswählen
Auswahl-Werkzeug: Bereich aufziehen markiert Objekte und Events;
Entf löscht den Bereich, Strg+D dupliziert dessen Objekte.
Strg+X/C/V schneidet aus, kopiert und fügt Objekte plus Events ein.
Die Anordnung bleibt erhalten; der Zielanker folgt dem Raster.
NPC/Event: einmal wählen, Doppelklick öffnet Bearbeitung
Im Events-Modus bietet Rechtsklick auf freiem Boden vier Vorlagen:
Text-NPC, Truhe, Tür und Schalter (mit Self-Switch-Seiten).
Rechtsklick auf Gelände: Spieler-Startposition setzen
Verschieben-Modus: Objekt mit Linksklick greifen und ziehen
Boden malen: Linksklick = Fläche, Shift+Klick = Radierer
Höhe malen: Linksklick = Berg, Shift+Klick = Senke,
             mehrfach klicken stapelt, +/- = Pinselgröße
Doppelklick in Objektliste: Kamera aufs Objekt richten
Event-/NPC-Liste: Klick = Kamera dorthin, Doppelklick = F6/F5
Objektaktionen: Rechtsklick; Drehen bleibt als Knopf/R sichtbar
"Auf Gelände absetzen" entfernt dort den Y-Versatz.
R: Auswahl drehen (+30 Grad), Umschalt+R: fein (+5 Grad)
Entf: löschen
Strg+Z: Rückgängig    Strg+Y: Wiederholen
Strg+S: Karte speichern
G: Raster 1 / 0,5 / 0,25 m oder ganz aus    Esc: Auswahl aufheben
Enter: Eigenschaften übernehmen
PNG/BMP einfach ins Fenster ziehen = Textur importieren

Werkzeugleiste (F-Tasten):
  F2 Karten-Eigenschaften (Wetter, Musik, Zufallskämpfe)
  F3 Materialbase    F4 Playtest starten
  Umschalt+F4 Playtest-Optionen (Startkarte, Position,
     Titelbild, Debug, Kampf-Test)
  F5 NPCs, Schilder und Objekte platzieren
  F6 Event-Editor    F7 Tileset    F8 Sound-Test
  F9 Datenbank (13 Register wie RPG Maker XP)
  F10 Probleme (Fehler/Warnungen, Doppelklick = Sprung)
  F11 Script-Editor

Modus (wie XP-Ebenen): Gelände, Objekte, Events.
Maßstab (wie XP-Zoom): 1/1 nah, 1/2 mittel, 1/4 weit.

Kamera: Mausrad = Zoom, Shift+Rad = Höhe,
rechte Maustaste ziehen = Umsehen. Strg+0 = Draufsicht,
F = Auswahl zentrieren. In der Draufsicht schiebt die rechte
Maustaste die Karte; das Rad ändert die sichtbare Fläche.
G = Raster | Esc = Auswahl frei | Entf = löschen
Pfeiltasten = Objekt oder Event/NPC um eine Rasterzelle schieben.

Boden/Höhe malen: Maus gedrückt halten und ziehen = Strich
(ein Strg+Z pro Strich). +/- = Pinselgröße, Shift = Radierer
bzw. Senke. Ring/Rahmen zeigt die echte Pinselfläche.
Zeichnen (XP-Werkzeuge): Stift = freier Strich, Rechteck und
Ellipse spannen beim Ziehen eine Form auf und füllen sie beim
Loslassen - ein Strg+Z nimmt die ganze Form zurück.
Füllen legt mit einem Klick EINE Bodenschicht über die ganze
Karte (statt vieler kleiner Stempel, ein Undo-Schritt).
Events/NPCs: im Modus Events oder mit Verschieben ziehen.

Links wie RPG Maker XP: Palette oben, Kartenbaum unten.
Ansicht: Bereiche vergrößern, Seitenleisten breiter/schmaler,
Inspektor ausblenden, Aufteilung zurücksetzen oder Log anzeigen.
Aufteilung, Fensterplatz, Werkzeug und das letzte Projekt
werden gemerkt (editor_settings.json neben dem Editor).
Karten: Rechtsklick im Kartenbaum (Neu, Eigenschaften,
Startkarte, Unterkarte, Kopieren/Einfügen, Löschen).
Doppelklick = Eigenschaften (F2). Ziehen = umhängen/umsortieren
(Reihenfolge und Tiefe werden gespeichert).
Rückgängig/Wiederholen: Toolbar-Pfeile oder Strg+Z / Strg+Y.
Strg+Umschalt+H zeigt den Verlauf: jeder Schritt hat einen Namen,
Doppelklick nimmt mehrere Schritte auf einmal zurück (B9).
Die vollständige Kürzel-Liste steht im Reiter "Tastenkürzel" (Umschalt+F1).
F1 erklärt das Fenster, das gerade vorne ist: im Hauptfenster diesen Text,
in einem Dialog den passenden Abschnitt im Reiter "Dialoge" (B9).
Die Maus zeigt zu vielen Feldern und Knöpfen einen kurzen Hinweis
(Tooltip) - eine halbe Sekunde still halten genügt.
In F9 und F11 wirkt Strg+Z/Y auf Einträge und Listen-Operationen;
beim Tippen in einem Eingabefeld bleibt es beim Undo des Feldes.
Ansicht > Farben stellt die Marker-Farben der 3D-Ansicht ein (Live-Vorschau).
Hilfe > Erste Schritte führt durch Projekt, Karte, Event und Playtest.
Bei wenig Platz lassen sich die Seitenleisten scrollen.
Playtest: speichert die Zielkarte und startet Rune3D.exe.
Umschalt+F4 wählt Startkarte, Startposition/Blick, Titelbild,
Debug-Modus und einen Kampf-Test mit Truppe (B8).
Solange der Playtest läuft, ist der Editor gesperrt; das
Fenster "Playtest läuft" beendet ihn auf Wunsch.

Karten, Projektstart und RGSS-Scripts werden in den Projektdateien
bearbeitet. Scripts sind keine Sandbox.)HELP";
}

} // namespace rune::editor
