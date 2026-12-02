# Handoff — was die nächste KI tun soll (Rune3D)

**Diese Datei ist der einzige Pflichttext.** Wer hier weiterarbeitet, liest sie
zuerst und vollständig. `ROADMAP.md`, `BACKLOG.md`, `architecture.md` und
`XP_VERGLEICH.md` sind Nachschlagewerke, keine Lesepflicht.

Stand: Branch `arena/40646a51-game-engine-v2`, Commit `3a4a490`. B9 ist fertig,
CI **4/4 grün** (Windows-Build, Windows-Tests, WARP, Artefakt-Start + UI-Smoke).
Working Tree sauber, `HEAD = origin`.

---

## 1. Arbeitsregeln (gelten unverändert)

1. **UI-Texte, Menü und Spiellogik kommen aus den XP-Default-Scripts** im
   Script-Editor (F11, `scripts.json`, `xp_default`) — nicht fest verdrahtet in
   `game/main.rb`. Die Engine liefert nur RGSS-Primitive und Backend, wie
   RPG Maker XP. `089 Main` bleibt im Editor gesperrt und läuft als Fiber.
2. **Portable Logik in Header, Win32 dünn darüber.** Kerne nach
   `src/editor/*.h` (ohne Windows-Typen), Fenster nach `*_win.h`. Kerne werden
   kopflos getestet, Fenster nur über die CI.
3. **Jeder Vertrag braucht eine Sabotage-Gegenprobe:** Fehler einbauen → Test
   muss rot werden → zurückbauen. Ohne Gegenprobe ist ein Vertrag wertlos.
4. **Kein Test-Rumprobieren.** Ein Fehler, der nicht sofort in die laufende
   Etappe gehört, wandert mit Symptom/Vermutung/Datei in `docs/BACKLOG.md`.
5. **Abnahme je Batch:** kopflose Tests grün, C++-Tests grün, Doku aktualisiert
   (auch `XP_VERGLEICH.md`), Commit + Push, **CI success 4/4**.
6. **Bewusste 3D-Abweichungen (A10) dokumentieren, nicht „fixen"** (Abschnitt 6).
7. Der Engine-Fallback darf nicht brechen: nacktes `game/`, ohne XP-Quelle und
   ohne Editor-Umgebung, muss weiter starten.

---

## 2. Umgebung und Werkzeuge

Die Arbeitsumgebung hat **kein Windows, kein mingw, keine D3D11-GPU, kein
CRuby**. Vorhanden: Node, `g++` (Linux), `ruby.wasm`.

```bash
# Portable C++-Tests (Muster; CI nimmt -O2 statt -O1)
g++ -std=c++20 -O1 -Wall -Wextra -Werror -Wno-unused-parameter \
    -Wno-missing-field-initializers -Isrc src/editor/json.cpp \
    tools/<name>_test.cpp -o /tmp/<name>
/tmp/<name> "$PWD"        # manche Tests brauchen die Repo-Wurzel als Argument

# Ruby-Spiellogik ohne Installation
node tools/ruby_wasm.mjs --all          # Erwartung: 79 OK / 7 bekannte Grenzen
node tools/ruby_wasm.mjs tools/lint_repo.rb   # Erwartung: 0 Fehler / 2 Warnungen
```

`json_test`, `shortcut_catalog_test`, `document_snapshot_test`,
`editor_colors_test`, `tooltip_test`, `help_context_test`, `editor_linkage_test`
brauchen die Repo-Wurzel als Argument; `terrain_test` braucht zusätzlich
`src/world/terrain.cpp`. Neue Tests **immer** in `build.ps1` **und**
`.github/workflows/ci.yml` eintragen.

Auf Windows (durch die CI oder den Nutzer):
`.\build.ps1 -Clean`, `.\build.ps1 -Test`, `.\build.ps1 -WarpTest`,
`.\tools\windows_runtime_smoke.ps1 -PackagePath <entpacktes Artefakt> -RequireUiTest`.

---

## 3. Auftragsliste — was zu tun ist

Reihenfolge = Priorität. Jeder Punkt nennt die Stelle und ein Abnahmekriterium.

### P1 — sichtbar für den Nutzer, klein genug für einen Batch

**3.1 Hilfe-Fenster: Größe ändern wirkt nicht auf die Inhalte**
`src/editor/help_dialog_win.h` — das Fenster hat `WS_THICKFRAME`, aber
`help_proc` behandelt kein `WM_SIZE`. Ziehen am Rand vergrößert nur den Rahmen.
*Zu tun:* Reflow wie im Script-Editor (`sc_layout`) oder `event_view` nutzen;
alternativ `WS_THICKFRAME` entfernen. *Abnahme:* portabler Layout-Test
(Controls passen bei Mindest- und Maximalgröße), Windows-Sichtprüfung.

**3.2 DPI-Wechsel in den neuen Fenstern**
`help_dialog_win.h`, `undo_history_win.h`, `colors_dialog_win.h`,
`first_run_dialog_win.h`, `playtest_dialog_win.h` behandeln kein
`WM_DPICHANGED`. Sie werden korrekt zur DPI des Hauptfensters erzeugt
(`ui_px`), wachsen aber beim Monitorwechsel nicht mit. Vorhandene Muster:
`event_view_win.h:330`, `script_dialog_win.h:1231`.
Mit erledigen: `tooltip_win.h` setzt `TTM_SETMAXTIPWIDTH` nur einmal — die
Breite muss dem neuen DPI folgen.
*Abnahme:* portabler Test für die Skalierungsrechnung, Sichtprüfung bei
100/125/150/200 %.

**3.3 Windows-Sichtprüfung von B9** (braucht den Nutzer oder einen Windows-Lauf)
Keiner der neuen Dialoge wird automatisiert geöffnet — siehe Abschnitt 4.
Die Prüfliste steht in Abschnitt 5. Ergebnis je Punkt nach `BACKLOG.md`.

### P2 — Wartbarkeit und echte Testlücken

**3.4 Undo-Restore kopflos prüfbar machen**
`db_restore_snapshot` (`editor_main.cpp`) und `sc_restore_snapshot`
(`script_dialog_win.h`) sind nur durch Verträge und Attrappen gedeckt; das
Zurückspielen (Auswahl klemmen, Register laden, `dirty`, Fokus) läuft in keinem
Test. *Zu tun:* den reinen Teil (Schnappschuss → neuer Zustand + gültige
Auswahl) in einen portablen Header ziehen und mit echten Fällen testen
(gelöschter Eintrag kommt zurück, angelegter verschwindet, Nummer außerhalb
des Bereichs, leeres Dokument).

**3.5 Editor-UI-Smoke auf B9 erweitern**
`tools/editor_ui_smoke.cpp` öffnet nur `RuneEditorMain`, `EventDlg`,
`PlacementDlg`, `ScriptDlg`, `ProjectDlg`, `PlaytestDlg`. Es fehlen: Farben,
Erste Schritte, Verlauf, Hilfe (drei Reiter, Kontext-F1) und **F9 samt Strg+Z**.
*Zu tun:* je Fenster ein Ablauf mit synthetischen Nachrichten (öffnen, ändern,
Undo, speichern, schließen). Tooltips lassen sich prüfen, indem das
Tooltip-Fenster gesucht und sein Text gelesen wird (`TTM_GETTEXT`), nicht durch
Mausbewegung.

**3.6 BACKLOG-Karteileichen aufräumen**
Drei Einträge stehen auf „offen", obwohl sie erledigt sind:
- „F9-Registerkarte zum Pflegen aller Schalter-/Variablennamen" → seit **B5**
  in F9 (`NumberedRegistry`, `db_is_numbered_area`).
- „F9-Fenster hat keine Scrollleisten" → seit **B5** über `event_view`.
- „Splat-Böden ohne Weich-Übergang" → seit **B7**:
  `Terrain::generate_splat(..., float blend = 0.0f)`, zwei Atlas-Zellen plus
  Gewicht an der Kante, Mischung im Pixel-Shader. `0` = harte Kante ist Absicht.

**3.7 Tooltips: Pflege und Dynamik**
`tooltip_catalog.h` führt Kennungen als **Zahl und Name** doppelt (der Vertrag
fängt Verschiebungen, aber die Pflege bleibt doppelt). Besser: gemeinsamer
Kennungs-Header je Fenster. Außerdem sind die Texte statisch — Zustände wie
„Rückgängig: Boden gemalt" oder „noch nicht gespeichert" fehlen
(`LPSTR_TEXTCALLBACK` + `TTN_GETDISPINFO`).
`tooltip_attach` läuft einmal beim Öffnen; heute erzeugt kein Fenster seine
Controls neu (F9 legt alle 16 Zeilen einmal an und blendet um). Diese Annahme
sollte ein Vertrag festhalten.

**3.8 Texte gegen die echte Bedienung abgleichen**
Die 177 Tooltip-Texte und 25 Hilfeabschnitte sind **aus dem Code gelesen**,
nicht aus der Bedienung. Die Tests prüfen Kennungen und Vollständigkeit, nicht
die Wahrheit eines Satzes. Beim Windows-Durchgang mitlesen und berichtigen.

### P3 — größere Brocken (nur mit Auftrag)

- **`editor_main.cpp` hat ~15.800 Zeilen.** Fenster sind ausgelagert, der Kern
  nicht. Weitere Scheiben herausziehen, jeweils mit Verträgen.
- **Diskriminierte Unions für MoveStep/ForceAction/Targets** (A7): Felder zeigen
  weiter alle Varianten. Muster: `ec_cond_field_visible`,
  `ec_variable_param_visible`, `ec_location_field_visible`.
- **MapCheck doppelt** (`game/engine/mapcheck.rb` und C++ `issues_scan_map`),
  seit 19j maschinell bewacht — trotzdem doppelte Pflege.
- **Zwei Anlagepfade für neue Projekte** (Editor und Ruby).
- **`terrain.tile` wirkt im Splat-Pfad nicht**: `generate_splat` nimmt keine
  Kachelgröße; die Kachelgröße steuert das Mal-Raster, nicht die Wiederholung.
  Autotiles fehlen weiter.
- **UX-Reste:** Spaltenbreiten nicht per Maus verstellbar, Leerraum unter
  „Übernehmen", knappe Buttons bei 1024 px.
- **Keine Lizenz und kein Beitragshinweis im Repo** — offene Frage an den Nutzer.

### Kleinigkeiten, bewusst ausgelassen

- F1 wirkt nicht während des **Ziehens im Kartenbaum** (eigene Schleife um
  `SetCapture(g.map_tree)`) — kein Dialog, sondern ein Ziehvorgang.
- F1 im Hilfe-Fenster öffnet den Abschnitt „Hilfe". Nicht falsch, wenig Nutzen.
- Der Erststart merkt den Playtest nur beim **erfolgreichen** Start; bricht er
  vorher ab, bleibt der Schritt offen. Gewollt, aber im Fenster nicht erklärt.

---

## 4. Was nicht getestet werden konnte

### 4.1 Was die CI stellvertretend prüft

Windows-Job bei jedem Push: beide EXEs bauen → `build.ps1 -Test` (echte
Dateihandles, Unicode-/Langpfade, Karten-/F9-Dateischutz, Ruby-Brücken) →
`-WarpTest` (D3D11-Software-Renderer) → Artefakt hochladen, **erneut entpacken**
und ohne installiertes Ruby starten → UI-Smoke mit synthetischen Nachrichten.
Für `3667f84`, `169d80f`, `a375387`, `3a4a490` war das jeweils **4/4 grün**.

### 4.2 Was auch die CI nicht prüft

Der UI-Smoke deckt fünf Abläufe ab: Kartenmarker, Spielerstart, F11-Code,
Playtest-Sperre, Projektwechsel. **Keiner der neu gebauten B9-Dialoge wird
geöffnet.** Ungetestet zur Laufzeit:

| Bereich | Lücke |
|---------|-------|
| F9 Datenbank | Öffnen, Registerwechsel, Neu/Löschen/Kopieren, „Anzahl ändern", Speichern/Neu laden, **Strg+Z/Y im echten Fenster** |
| F11 Undo | `sc_undo_action`/`sc_redo_action` werden nicht ausgelöst |
| Farben | Liste, Hex-Übernahme, `ChooseColorW`, Zurücksetzen, Speichern, **Live-Vorschau in 3D** |
| Erste Schritte | Auto-Öffnen beim Start, Häkchen aus echten Daten, Sprungknöpfe, „Nicht mehr anzeigen" |
| Verlauf | Zeilen, Doppelklick, „Bis hierhin rückgängig" |
| Hilfe | drei Reiter, Suche, **Kontext-F1**, F1 in modalen Schleifen |
| Tooltips | Erscheinen, richtiger Text, richtige Zuordnung **je Fensterklasse**, Umbruch, deaktivierte Controls |
| Undo-Restore | `db_restore_snapshot`/`sc_restore_snapshot` laufen nirgends (nur Vertrag + Attrappe) |
| Darstellung | Pixel, Lesbarkeit, Kontrast der Marker-Farben, DPI-Stufen, Monitorwechsel |
| Bedienung | Tab-Reihenfolge, Fokusrechtecke, Esc/Enter, Screenreader, echte Tasten (`GetAsyncKeyState`), Mausziehen, Drag&Drop |

### 4.3 Ruby: die sieben WASI-Grenzen (erwartet, kein Fehler)

`menu_test`, `runtime_boot_test`, `xp_scenes_test` → `SystemStackError`
(kleinerer Stack). `project_test` → `File#flock` fehlt, dadurch auch zwei
`touch`-Prüfungen. `xp_manifest_test` → Dateirechte (`ENOTSUP`).
`prepare_material_live_test` → `IO.popen`/Prozesse fehlen. `tex_import_test` →
braucht `build/RuneEditor.exe`. Die CI fährt sie mit echtem Ruby.
**Ändert sich die Zahl 79/7, ist etwas echt kaputt.**

### 4.4 Grenzen der Prüfwerkzeuge selbst

- `tools/editor_linkage_test.cpp` ist ein **Scanner, kein Compiler**: er liest
  Text mit eingebundenen Headern, entfernt Kommentare/Literale und
  Präprozessorzeilen. Er kennt keine `#ifdef`-Zweige, keine Makros, die
  Funktionen erzeugen, keine Templates, keine Überladungsauflösung. Er prüft
  genau zwei Fehlerklassen: Aufruf vor Deklaration, `static` nach `extern`.
- **Vertragstests prüfen Text, nicht Verhalten** (`tooltip_test`,
  `help_context_test`, Teile von `document_snapshot_test`).
- **Win32-Attrappen** prüfen Typen gegen nachgebaute Signaturen. Weicht die
  Attrappe von Windows ab, ist der Test grün und der Build rot — genau so
  entstand der B9-Build-Bruch, den erst die CI sah.

---

## 5. Nachprüfliste auf echtem Windows

Vorbereitung: `.\build.ps1 -Clean`, `-Test`, `-WarpTest`, dann
`build\RuneEditor.exe` mit einem **neuen, leeren** Projekt öffnen.

1. Erststart geht von selbst auf; vier Schritte offen. Projekt wählen, Karte
   anlegen, Event anlegen, Playtest starten → Häkchen ziehen nach, auch wenn
   der Schritt ohne das Fenster erledigt wurde. „Nicht mehr anzeigen" →
   Neustart bleibt zu, über Hilfe weiter erreichbar.
2. Farben: 14 Zeilen, Muster passt zum Listenwert. `#C49A6C` übernehmen →
   **sofort** in 3D sichtbar. `#xyz` → Meldung, Wert bleibt. Farbwähler,
   Zurücksetzen je Farbe und alle, Speichern, Neustart → Werte bleiben.
   Kontrast auf hellem und dunklem Boden ansehen.
3. F9: ändern/anlegen/löschen/kopieren/„Anzahl ändern" mit Strg+Z und Strg+Y.
   Schalter- und Variablennamen müssen mit zurückkommen. Im Eingabefeld wirkt
   Strg+Z nur auf den Text. Nach „Neu laden" ist der Verlauf leer.
4. F11: Neu/Löschen/Einfügen/Duplizieren/Verschieben mit Strg+Z/Y; im Codefeld
   bleibt Strg+Z beim Text.
5. F1 im Hauptfenster → „Bedienung"; Umschalt+F1 → „Tastenkürzel"; F1 in F9,
   F11, F6, F7, Farben, Verlauf, Erststart → passender Abschnitt unter
   „Dialoge". Ebenso in **modalen** Dialogen: F2, Neue Karte, F5,
   Playtest-Optionen, Grafik-Browser, Asset-Browser.
6. Maus eine halbe Sekunde still halten → Tooltip erscheint, bricht um, ist
   lesbar — auch in den Scroll-Panels. **Je Fensterklasse gegenprüfen:**
   Platzieren „Art" (8401) darf nicht den Asset-Browser-Text zeigen,
   Bilderliste (8420) nicht „Übernehmen".
7. Hilfe-Fenster am Rand ziehen (P1 3.1) und DPI-Stufen fahren (P1 3.2).

Ältere Abläufe: `WINDOWS_MAIN_LIVE_TEST.md`, `WINDOWS_MATERIAL_LIVE_TEST.md`,
`WINDOWS_RUBY_LIVE_TEST.md`, `WINDOWS_BATTLE_LIVE_TEST.md`.

---

## 6. Bewusste Grenzen — nicht „fixen"

- **Undo über mehrere Dokumente hinweg** gibt es nicht: Karte, F9 und F11 haben
  je einen eigenen Verlauf.
- **A10** (ausführlich in `ROADMAP.md`): `Graphics.width/height` = Fensterpixel,
  `play_movie` = Warnung + `false`, `GameMap.tile_id` = 0 / `terrain_tag` =
  Bodenhöhe, `Tilemap.draw/update` = No-Op, `freeze/transition` nur Merker,
  kein 2D-Kampffenster/Spriteset_Battle, FigureSprite unsichtbar, Gesichter
  prozedural.
- **Level-Up ohne Klassentabellen**, `$game_party.steps` feiner als XP, Menü
  deckt nicht alle XP-Szenen ab.

---

## 7. Fallstricke aus der Praxis (sparen Stunden)

- **`WM_KEYDOWN` geht ans fokussierte Control**, nicht an den Dialog.
  Dialog-Tasten gehören in die Nachrichtenschleife **vor** `IsDialogMessageW`;
  in Eingabefeldern bleibt das native Undo des Controls.
- **Modale Dialoge haben eigene Schleifen** (`modal_loop`, Platzieren,
  Playtest-Optionen, Grafik-/Asset-Browser). Die F-Tasten-Abfrage der
  Hauptschleife läuft dort nicht — sie fragen `help_context_handle_f1`.
- **`static` nach nicht-statischer Vorwärtsdeklaration ist ein Compile-Fehler.**
  Wächter: `tools/editor_linkage_test.cpp`.
- **Include-Ebene:** portable Header mit eigenem Namespace auf **Dateiebene**,
  `*_win.h` **innerhalb** `namespace rune::editor`.
- **Control-Kennungen sind nur je Fenster eindeutig** (8401 = Platzieren-Art
  und Asset-Ordner). Kataloge müssen die Fensterklasse mitführen.
- **`JsonValue`:** kein `double`-Konstruktor → `make_num(v, true)`; kein
  `is_bool()` → `type_of() == JsonValue::Type::Bool` und Mitglied `b`.
  `json_write` liefert Pretty-JSON — Tests nie gegen Rohtext vergleichen.
- **`build.ps1` muss CRLF behalten** (774 Zeilenenden). PowerShell-Rewrites
  zerstören sonst Umlaute in C++-Quellen.
- **CI-Logs sind hier nicht abrufbar** (Download-Host gesperrt). Fehler lokal
  nachbauen; bei Flake `gh run rerun <id> --failed`. Eine Runde dauert ~8 min.
- **Pipe-Falle:** `bin | tail` verschluckt den Exit-Code — in Datei umleiten
  und `echo $?` prüfen.
- **Sandbox-Reset:** `/tmp` ist leer, `HEAD` fällt auf `7d4023a` zurück. Dann
  `git fetch` + **mixed** reset auf `origin/<branch>` (nie `--hard`/`clean`),
  WASI-Pakete neu laden (Einrichtung steht im Kopf von `tools/ruby_wasm.mjs`).
- **Kampf nie direkt `Battle.start`** — immer `Game.battle_start`.
- Neue `game/engine/*.rb` brauchen `Backend::ROLLEN` + `require` in `boot.rb`
  (`tools/backend_test.rb` wacht darüber).

---

## 8. Wenn etwas fertig ist

Commit mit klarer Beschreibung (Symptom, Fix, Tests, Gegenprobe, Offen),
Push auf den aktuellen Branch, **CI 4/4 abwarten**, dann diese Datei
aktualisieren: erledigte Punkte aus Abschnitt 3 streichen, neue Funde
eintragen, Stand-Commit oben ändern. Neue Fehler, die nicht in den laufenden
Batch gehören, nach `docs/BACKLOG.md`.
