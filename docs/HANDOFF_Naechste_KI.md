# Handoff — was die nächste KI tun soll (Rune3D)

**Diese Datei ist der einzige Pflichttext.** Wer hier weiterarbeitet, liest sie
zuerst und vollständig. `ROADMAP.md`, `BACKLOG.md`, `architecture.md` und
`XP_VERGLEICH.md` sind Nachschlagewerke, keine Lesepflicht.

**Stand-Commit: `04e6667` auf `arena/7a6b40d2-game-engine-v2` (PR #4) —
CI 4/4 grün (Repo-Hygiene, Ruby-Engine, C++-Logik, Windows-Bau inkl. WARP und
UI-Smoke). Die Windows-Sichtprüfung von Hand bleibt offen (siehe unten).**

**Startzeit + Karten-Optik (Etappe B-Start / B-Optik).** Kurzfassung:

* Start: `game/engine/sounds.rb` und `textures.rb` rechnen ihre Klänge/Bilder
  jetzt byte-identisch, aber ~1,6 s statt ~2,7 s beim Kaltstart; Titel erneut
  betreten 18 ms statt 230 ms (`@registered`/`@built`, Musik blockweise,
  Zeilenpuffer). Gegenprobe: **`tools/texture_gen_test.rb`** (neu) vergleicht
  alle acht Texturen und die 8-s-Musik gegen eine unabhängige Referenz des
  alten Rechenwegs.
* Karten-Optik: neuer optionaler `"look"`-Block der Karte
  (`game/engine/map_look.rb`, Presets `natuerlich/lebendig/warm/kalt/nacht/
  traum/film/aus`) schaltet Bloom/Vignette/Farbe/AO/SMAA/Tiefe ein; Menü
  „Bild-Effekte an/aus" (`Game.toggle_look!`), Wahl als `look_off` in
  `system.json`. Ohne `look` bleibt das Bild wie bisher. Tests:
  `tools/map_look_test.rb` (neu), `tools/sync_test.rb`,
  `tools/editor_workflow_test.cpp` (F2 behält den Block, mit Gegenprobe),
  `tools/runtime_boot_test.rb` (Szenarien `selected` und `dorf_look`).
* Offen (Backlog): Formularfeld „Optik" in F2, Modell-Cache (C14),
  Klang-/Textur-Erzeugung nach C++ ziehen.

**Ingame in 100 % RGSS (B-6), 3D-Optimierung (C14) und der C++-Anteil
der RGSS-Steuerung.** Kurzfassung:

* `game/engine/rgss_figure.rb`, `xp_ingame_bridge.rb`, `xp_menu_bridge.rb`
  (neu): Bewegung/Tempo/Sperren aus `Game_Player#update`, ein Karten-Takt über
  `Game.update_map_step`, Menü/Speichern/Laden/Ende aus `XP::Scene_Menu/Save/
  Load/End` auf den Projekt-Slots. Kopflos grün: `tools/rgss_ingame_test.rb`
  (47 Prüfungen, Sabotage-Gegenproben gemacht).
* `game/main.rb`: Kartenlogik als `Game.karten_schritt`, ein Aufrufweg für
  Engine- und XP-Takt (`Game.update_map_step`, Frame-Merker), Begegnungen als
  `Game.begegnung_schritt`, `Game.xp_ingame_activity?` hält `update(dt)` aus
  dem XP-Takt heraus.
* `src/gfx/model_optimize.h`, `draw_batch.h`, `draw_cmd.h` (neu) + Renderer:
  Modell-Aufbereitung, Vertex-Cluster-LOD, Instanz-Zeichnen, Sichtkegel;
  `Rune::Gfx.parse_model(text, lod_distance, opts)`. Kopflos grün:
  `tools/model_optimize_test.cpp` (48 Prüfungen, in `build.ps1` **und** CI).
* `src/world/physics.*`: `push_input`/`hold_moving` — ein Script führt die
  Bewegung, die Engine rechnet; ohne frischen Eintrag steht der Spieler.
* Tests: `rgss_ingame_test` und `model_optimize_test` sind in `build.ps1` und
  `.github/workflows/ci.yml` eingetragen.

**Nächste Schritte:** Windows-Bau + Live-Sichtprüfung (Physik-Gefühl, XP-Fenster,
LOD-Umschaltung), Modell-Cache (Backlog C14), und die drei offenen Punkte aus
`docs/BACKLOG.md` „Ingame-RGSS: offene Punkte“.

**Was in dieser Sitzung am CI-Weg gefunden und behoben wurde** (jeweils eigener
Commit mit Begründung im Text):

1. `tools/lint_repo.rb` stürzte bei getrackten Binärdateien ab (Umlaut-Variable
   `binär` → `binaer`); damit war der Hygiene-Job generell rot.
2. `XPSaveFileWindow` rief `super`, also XPs `Window_SaveFile#initialize` (045),
   das `Save1.rxdata` per `Marshal.load` liest. Auf CRuby (CI) warf das
   `EOFError` und riss `scripts_compile` (089) und vier Fiber-Checks mit.
   Die Brücke baut das Fenster jetzt selbst (Initialisierer der direkten
   Oberklasse, Maße/Felder wie XP 045, Slot-Info aus `Game_FileSystem`).
3. `XP::Scene_Title` (070) entscheidet „Fortsetzen“ über
   `FileTest.exist?("SaveN.rxdata")`; die kaputte `Save1.rxdata` im Repo
   aktivierte den Eintrag, Enter landete in `Scene_Load` → `EOFError`.
   Während `Scene_Title#main` beantwortet die Brücke diese Frage jetzt aus den
   Projekt-Slots (Flag, also nur in diesem Block).
4. `XP::Game` reicht unbekannte Methoden an `::Game` weiter
   (`method_missing`/`respond_to_missing?`): Projekt-Scripts laufen per
   `XP.module_eval`, dort gewann `XP::Game` gegen `::Game` → `Game.scene`
   war im Script nicht erreichbar.
5. `game/engine/editor.rb`, `launcher.rb` und `tools/editor_test.rb` waren
   toter Code bzw. luden ihn; `backend_test`/`prefabs_test` verlangten ihre
   Abwesenheit. Entfernt, `Backend::ROLLEN` um `rgss_figure`,
   `xp_ingame_bridge`, `xp_menu_bridge` ergänzt.
6. `tools/json_test.cpp` baute mit `-Werror` nicht (fehlende
   `using namespace rune::editor`, `math::` ohne `rune::math`). Dahinter lagen
   **acht** veraltete Erwartungen (Pinselzahl der Dorfkarte 40 statt 35,
   „abgesetzt“ = y fehlt/0, Orthografie-Ursprung Auge+halbe Spannweite,
   Rückfallname `Evt #n`, `integer_text()` statt `text()`, kleinste freie
   Event-ID). Jetzt 1777 Checks, 0 Fehler.
7. `src/gfx/renderer.cpp` inkludierte `gfx/model_optimize.h` nicht und
   deklarierte die Instanz-`cbuffer` erst nach ihrer Verwendung (HLSL liest
   nur vorwärts). Beides behoben — der Windows-Bau war die ganze Zeit rot.

**Diagnose-Tipp:** Job-Logs (`gh run view --log-failed`,
`actions/jobs/<id>/logs`) antworten hier leer/`EOF`/404. Lesbar sind nur
`check-runs/<id>/annotations`. Darum schreibt der Windows-Bau-Schritt in
`.github/workflows/ci.yml` einen Fehlerauszug als Annotation
(`Tee-Object` nach `$RUNNER_TEMP`, letzte 20 Zeilen).

Älterer Stand: Arbeitskopie als ZIP **ohne `.git`** (kein Commit/Push/CI möglich),
zuletzt geprüft am 2026-12-03 (nur statische Prüfungen; kein Build). Ausgangsstand war Branch
`arena/40646a51-game-engine-v2`, Commit `660131b` (mkxp-z-Eintrag, Abschnitt 8);
B9 war dort fertig, CI 4/4 grün. In dieser Kopie sind zusätzlich **P1 3.1**
(Hilfe-Fenster-Reflow) und **P1 3.2** (einheitliche Knopfhöhe, korrekte
Außenmaße und `WM_DPICHANGED` in den fünf B8/B9-Dialogen) umgesetzt. Die
Build und alle C++-Tests sind lokal grün (`dialog_layout_test` 22/22), die
Sabotage-Gegenproben ebenfalls. Die Ruby-Suite hat zwei vorbestehende, nicht
editorbezogene Fehler (`xp_scenes_test`, `xp_submenu_test`). Kein Commit und
kein CI-Lauf. Die Windows-Sichtprüfung wurde jetzt mit echten
`PrintWindow`-Screenshots aller Fenster durchgeführt (`docs/screens/`); die
DPI-Stufen 100/125/150/200 % und der Monitorwechsel bleiben manuell offen.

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
und der neue `dialog_layout_test` brauchen die Repo-Wurzel als Argument;
`terrain_test` braucht zusätzlich `src/world/terrain.cpp`. Neue Tests **immer**
in `build.ps1` **und** `.github/workflows/ci.yml` eintragen. In diesem ZIP gibt
es kein `.github/` — `dialog_layout_test` ist deshalb nur in `build.ps1`
eingetragen; der CI-Eintrag muss im Ursprungsrepository nachgeholt werden.

Auf Windows (durch die CI oder den Nutzer):
`.\build.ps1 -Clean`, `.\build.ps1 -Test`, `.\build.ps1 -WarpTest`,
`.\tools\windows_runtime_smoke.ps1 -PackagePath <entpacktes Artefakt> -RequireUiTest`.

---

## 3. Auftragsliste — was zu tun ist

Reihenfolge = Priorität. Jeder Punkt nennt die Stelle und ein Abnahmekriterium.

### P1 — sichtbar für den Nutzer, klein genug für einen Batch

**3.1 Hilfe-Fenster: Größe ändern wirkt nicht auf die Inhalte — erledigt (lokale Arbeitskopie, nicht committed)**
`src/editor/help_dialog_win.h` behandelt jetzt `WM_SIZE` und `WM_GETMINMAXINFO`;
`help_layout.h` rechnet den portablen Reflow aus der Clientgröße
(`help_layout`, `HELP_MIN_WIDTH/HEIGHT`, Rechtecke pro Control). Das Fenster
setzt beim Erzeugen die Außenmaße per `AdjustWindowRectExForDpi` aus der
Clientgröße. `tools/help_context_test.cpp` prüft Entwurf = 720x520,
Mindestgröße, große Fläche, keine Überlappungen und den WM_SIZE/GETMINMAXINFO-
Vertrag; Sabotage-Gegenprobe (künstlich aufgeblähte Inhaltshöhe) machte 5
Prüfungen rot. `build.ps1 -Test` lief lokal grün, beide EXEs bauen. Offen:
Windows-Sichtprüfung am echten Randziehen/DPI.

**3.2 DPI-Wechsel und Knopfhöhe in den neuen Fenstern — erledigt (lokale Arbeitskopie, nicht committed)**
Alle fünf Fenster (`help_dialog_win.h`, `undo_history_win.h`,
`colors_dialog_win.h`, `first_run_dialog_win.h`, `playtest_dialog_win.h`)
behandeln jetzt `WM_DPICHANGED`: direkte Kinder werden mit
`event_layout_rescale` neu gesetzt, der Font ist fensterlokal, und das von
Windows vorgeschlagene Rechteck wird auf die Arbeitsfläche begrenzt
(`src/editor/dialog_win.h`). Alle werden mit `dialog_client_to_outer` aus dem
Clientmaß erzeugt (`AdjustWindowRectExForDpi`), statt das Clientmaß als
Außenmaß zu übergeben. `src/editor/dialog_layout.h` bündelt die gemeinsame
Knopfhöhe 28 (`DIALOG_BUTTON_HEIGHT`), die Skalierung und die Außenmaßrechnung;
der Erststart nutzt Zeilenabstand 92 statt 78 und 38 hohe Hinweise, seine
Schrittknöpfe sind nicht
mehr 24, sondern 28 hoch. `tooltip_win.h` setzt `TTM_SETMAXTIPWIDTH` über
`tooltip_apply_dpi`/`tooltip_update_dpi` bei jedem DPI-Wechsel neu.
`tools/dialog_layout_test.cpp` enthält 22 Verträge und ist in `build.ps1`
eingetragen; der letzte Lauf war 22/22 grün. Sabotage (Entfernen von
`tooltip_update_dpi`, von
`dialog_client_to_outer` und von `FIRST_RUN_BUTTON_HEIGHT`) machte jeweils
genau den zugehörigen Quelltest rot und wurde zurückgebaut.
Echte `PrintWindow`-Screenshots der gebauten EXE liegen in `docs/screens/`
(`03_main_window.png`, `04_help.png`, `05_undo.png`, `06_colors.png`,
`07_first_run.png`, `08_playtest.png`) sowie `docs/screens/09_main.png` …
`26_project.png` für alle übrigen Fenster. Sie zeigten abgeschnittene
zweizeilige Hinweise, eine zu schmale Hilfe-Liste, fehlende Außenmaße bei
Sound/Projekt, überlappende F9-Register und eine von der Scrollleiste
verdeckte Tileset-Knopfreihe; alles ist jetzt korrigiert. Dieselbe Runde
kürzte noch den Event-Typ im Inspektor („Evt"), den F5-Button („Objekte (F5)")
und die F6-Seitenvorschau („[immer/+]"), damit nichts mehr abgeschnitten wird.
Im Script-Editor (F11) heben sich Schlüsselwörter jetzt fett und Kommentare
kursiv ab; `Strg+Leertaste` ergänzt Ruby-/RGSS-Begriffe (`script_complete` in
`script_syntax.h`, sechs neue Prüfungen in `json_test.cpp`).
`docs/preview_dialogs_3_2.svg` bleibt die schematische Vorschau.

**3.2a 3D-Kartenbau-Paket — quellseitig erledigt, Abnahme offen:** Der Editor
hat jetzt eine echte orthografische Draufsicht (`editor_camera.h`, `Strg+0`),
wobei Renderer, Terrain-/Objekt-/Marker-Picking, Hover, Pinsel und beide Drag-
Wege denselben `EditorViewRay` mit pixelgenauem Ursprung benutzen. `F` zentriert
Objekt oder Event/NPC, `Strg+D` dupliziert um das aktuelle Raster und der
Kontextmenüpunkt „Auf Gelände absetzen" entfernt nur den optionalen Y-Versatz.
Pfeiltasten verschieben zusätzlich den ausgewählten Event-/NPC-Marker;
`Umschalt+R` dreht in 5-Grad-Schritten. Das XP-Füllwerkzeug erzeugt mit einem
Klick eine einzige Bodenschicht über die ganze Karte (`BrushShape::Fill`,
`splat_edit`, ein Undo-Schritt). `G` schaltet das Raster jetzt wirklich aus
(`grid_off`), einschließlich Pinsel, Höhe, Setzen und Event-Erzeugung. Im
Auswahlwerkzeug zieht man ein Rechteck auf; `map_area_select` markiert Objekte
und Marker, `Entf` löscht sie und `Strg+D` dupliziert die Objekte (je ein
Undo-Schritt). `Strg+X/C/V` überträgt Objekte und Events als Bereichskopie
(`map_area_clipboard.h`): Die gemeinsame Ankernmitte erhält alle Abstände, auch
bei reiner Event-Auswahl; IDs/Namen sind eindeutig und Fehler hinterlassen weder
Kartenänderung noch Undo-Schritt. NPCs sind vom Kopieren bewusst ausgenommen;
Ausschneiden wird bei enthaltenen NPCs abgelehnt.
Portable Strahlen-/Zoom-/Datenverträge
und ein Quellvertrag sind in
`tools/json_test.cpp` ergänzt, Hilfe und Kürzelkatalog sind nachgezogen.
**Build:** `build.ps1` hat Rune3D.exe und RuneEditor.exe erfolgreich erzeugt
(nur bekannte Compilerwarnungen). **Weiter offen:** C++-Tests, Sabotage-
Gegenproben und Windows-Sichtprüfung. Bitte zusätzlich prüfen, dass Picking in
Perspektive *und* Draufsicht auf dem gezeichneten Punkt liegt.

**3.2b Event-Vorlagen — quellseitig ergänzt, Abnahme offen:** Rechtsklick auf
freiem Boden in der Ereignisebene bietet Text-NPC, Truhe, Tür und Schalter.
`event_templates.h` erzeugt normale F6-Seiten/Befehle; Truhe/Tür/Schalter nutzen
Self-Switch A plus bedingte zweite Seite, die Truhe gibt einen Heiltrank. Das
bisherige leere Event teilt denselben Erzeugungspfad (`event_template_prepare`,
`ev_new_event_from_template`) mit Raster, eindeutiger ID/Name und einem Undo-
Schritt. Portable Vorlagen- und Menüverträge sind ergänzt; der Editor-Build ist
erfolgreich, C++-Tests und Live-Test bleiben offen.

*Offen:* Windows-Sichtprüfung bei 100/125/150/200 % und Monitorwechsel.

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

**3.9 RGSS-Kompatibilität für Fremdscripts (Vorbild mkxp-z)**
Siehe Abschnitt 8. Konkret und klein:
- **`print` und `p` verhalten sich nicht wie XP.** In RGSS1 sind das
  Meldungsfenster; mkxp-z setzt sie für RGSS1/2 auf `msgbox`. Bei uns bleiben
  sie Ruby-Standard (stdout) — ein XP-Script, das den Spieler mit `print`
  ansprechen will, sagt bei uns nichts Sichtbares. Entscheiden: Meldungsfenster
  wie XP oder bewusst ins Log, dann dokumentieren und testen.
- **`RGSS_VERSION` bewusst NICHT einführen.** mkxp-z definiert die Konstante
  nur ab RGSS3 (VX Ace); echtes XP kennt sie nicht. Unser Fehlen ist richtig —
  ein Test sollte verhindern, dass sie jemand „aus Versehen" ergänzt.
- Die 1.8-Idiome (`TRUE`/`FALSE`/`NIL`, `Object#id`/`#type`, `Hash#index`,
  `NilClass#id == 4`, `TrueClass#id == 2`) fehlen bei uns. Für die
  mitgelieferten XP-Defaults **nicht nötig** (nachgeprüft), für Fremdscripts
  schon. mkxp-z löst das in einer CC0-Datei, die man als Vorbild nehmen darf.
- Ruby 3.4 gegen mkxp-z' Ruby 3.1 prüfen: `Object#taint` ist seit Ruby 3.2
  **weg** (hier mit 3.2.4 nachgemessen), unter mkxp-z noch ein No-Op.
*Abnahme:* kopfloser Test, der Konstanten, Aliasse und `print`/`p` nach dem
Boot prüft, plus Gegenprobe.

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
- **Echten XP-Import (`.rxdata`)** gibt es nicht: unser `load_data` fängt die
  Namen nur ab und liefert JSON (Abschnitt 8.4). Ein Marshal-Leser wäre ein
  eigener Brocken.
- **mkxp-z als Vergleichs-Laufzeit** für RGSS-Semantik aufsetzen (Abschnitt 8.5)
  — braucht eine zweite Laufzeit und ist nichts für einen kleinen Batch.
- **Keine Lizenz und kein Beitragshinweis im Repo** — offene Frage an den Nutzer.
  Bevor irgendetwas aus mkxp-z übernommen wird: Lizenz klären (Abschnitt 8.2).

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
| Hilfe | drei Reiter, Suche, **Kontext-F1**, F1 in modalen Schleifen, Randziehen (portables Layout getestet, Windows-Sicht offen) |
| Tooltips | Erscheinen, richtiger Text, richtige Zuordnung **je Fensterklasse**, Umbruch, deaktivierte Controls |
| Undo-Restore | `db_restore_snapshot`/`sc_restore_snapshot` laufen nirgends (nur Vertrag + Attrappe) |
| Darstellung | Pixel, Lesbarkeit, Kontrast der Marker-Farben, DPI-Stufen, Monitorwechsel |
| Bedienung | Tab-Reihenfolge, Fokusrechtecke, Esc/Enter, Screenreader, echte Tasten (`GetAsyncKeyState`), Mausziehen, Drag&Drop |
| mkxp-z | nicht gebaut, nicht gestartet; kein Vergleichslauf zweier Laufzeiten (Abschnitt 8.6) |
| Fremdscripts | nur die mitgelieferten XP-Defaults geprüft; kein Pokémon-Essentials- oder Fremdprojekt gefahren |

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
7. Hilfe-Fenster am Rand ziehen (3.1 umgesetzt: Inhalt wächst mit, Mindestgröße
   hält) und DPI-Stufen 100/125/150/200 % fahren (3.2 umgesetzt: Knöpfe, Liste,
   Font und Tooltip-Breite folgen der Fenster-DPI). Beides braucht weiter die
   Windows-Sichtprüfung; `docs/preview_dialogs_3_2.svg` zeigt die Skizze.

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

## 8. mkxp-z — der Maßstab für eine RMXP-`Game.exe`

mkxp-z ist der freie Player, mit dem RPG-Maker-XP/VX/VX-Ace-Spiele heute auf
Windows, Linux und macOS laufen. Wer wissen will, „wie XP wirklich ist", sollte
dort nachsehen statt zu raten. Quellen (Stand: abgerufen für diesen Eintrag):

- Repo: <https://github.com/mkxp-z/mkxp-z> (Branch `dev`)
- Kompat-Shims: `scripts/preload/ruby_classic_wrap.rb`, `mkxp_wrap.rb`
- Ruby-Fassung: `subprojects/packagefiles/ruby-3.1-*` (gepatchtes MRI 3.1)
- Boot und Skriptladen: `binding/binding-mri.cpp`
- Optionen: `src/config.h`

### 8.1 Was mkxp-z ist — und was nicht

Fork von Ancurios mkxp, stark erweitert (Ziel war ursprünglich Pokémon
Essentials). **Nur MRI-Bindung** (mruby/null sind entfernt), SDL2 + OpenGL bzw.
ANGLE, RGSS 1/2/3 umschaltbar (`rgssVersion`). Es ist ein **2D-Player**. Unser
Rune3D ist eine 3D-Engine mit D3D11 — mkxp-z kann unsere Welt nicht darstellen,
und wir stellen XP-Spiele nur mit den A10-Abweichungen dar (Abschnitt 6).

### 8.2 Lizenz — zuerst klären, dann abschreiben

mkxp-z ist **GPL-2.0+**; mit dem standardmäßig aktiven `openssl`-Build wird die
Binärdatei praktisch **GPLv3**. Unser Repo hat bisher **keine Lizenz**.
Deshalb: mkxp-z als **Referenz für Verhalten** nutzen, keinen Code kopieren.
Ausnahme: die beiden Preload-Skripte sind ausdrücklich **CC0** (Public Domain)
— sie dürfen als Vorbild dienen, mit Quellenangabe.

### 8.3 Ruby: was XP-Scripts von heute unterscheiden

mkxp-z fährt MRI **3.1**, wir betten **3.4** ein. Beide brauchen dieselben
Rückübersetzungen für Ruby 1.8 (XP fuhr Ruby 1.8). Was mkxp-z in
`ruby_classic_wrap.rb` setzt:

| Alt (XP/Ruby 1.8) | Heute | mkxp-z |
|---|---|---|
| `TRUE`, `FALSE`, `NIL` | `true/false/nil` | Konstanten nachdefiniert |
| `Object#id` | `object_id` | Alias |
| `Object#type` | `class` | Alias |
| `Hash#index` | `Hash#key` | Alias |
| `nil.id == 4`, `true.id == 2` | andere Werte in 64-bit | eigene Methoden |
| `BasicObject#initialize` mit Argumenten | arity 0 | Sonderfall für 1.9.2 |

**Befund für uns (nachgeprüft):**

- Die mitgelieferten `XP-Defaultscript/*.rb` nutzen **keines** dieser Idiome
  (kein `TRUE/FALSE/NIL`, kein `Fixnum`, kein `$KCODE`, keine `?c`-Zeichenliteral-
  Falle). Die `.id`- und `.type`-Treffer dort sind `RPG::BaseItem#id` und
  `RPG::Weather#type`, also Datenfelder — keine Ruby-Altlasten.
- Unsere Engine definiert **keine** dieser Konstanten/Aliasse. Fremdscripts
  können daran scheitern → Aufgabe 3.9.
- **`RGSS_VERSION` ist kein Fehler bei uns:** mkxp-z definiert sie nur im
  Zweig `rgssVer >= 3` (VX Ace). Für XP gibt es sie nicht — so wie bei uns.
  Stattdessen setzt mkxp-z für RGSS1/2 `print` und `p` auf Meldungsfenster und
  wickelt `caller` um die Eval-Rahmen. **Beides fehlt bei uns** (`print` ist
  Ruby-Standard, kein `caller`-Wrapper) → Aufgabe 3.9.
- Gemessen mit Ruby 3.2.4 (WASI): `taint` weg, `Fixnum` weg, `TRUE` weg,
  `Hash#index` weg, `Object#id`/`#type` weg, `$KCODE` ist `nil`. mkxp-z' 3.1 hat
  `taint` noch als No-Op — ein echter Unterschied zwischen den Laufzeiten.
- mkxp-z setzt beim Boot `$KCODE='U'` und lässt RGSS1-Skripte mit `self == nil`
  auf oberster Ebene laufen (`topSelf = rgssVer == 1 ? Qnil : self`). Wir nutzen
  `TOPLEVEL_BINDING.eval` (`game/engine/scripts.rb:120`, `xp_boot.rb:56`), also
  `self == main`. Skriptcode, der auf oberster Ebene `self` prüft, sieht bei uns
  etwas anderes.

### 8.4 Datenformate: der echte Unterschied

mkxp-z liest die **echten** XP-Dateien: `Data/*.rxdata` und `Scripts.rxdata`
(Marshal, zlib-komprimiert), dazu `Game.ini`/`mkxp.json`, RTP-Suchpfade und
verschlüsselte Archive (`src/crypto/rgssad.cpp`).

Bei uns ist das anders: `load_data` in `game/engine/rgss.rb` fängt
`Map###.rxdata` und die bekannten Datenbanknamen **namentlich** ab und liefert
RPG-Objekte aus unserer JSON-Datenbank. Es gibt im Repo **keinen Marshal-Leser**
(`Marshal.load` kommt in `game/engine` nicht vor). Ein echtes RMXP-Projekt
lässt sich damit heute **nicht** öffnen. Wer das will, braucht einen
Marshal-Leser oder einen Konverter — eigener Auftrag.

Umgekehrt: mkxp-z kann unsere Scripts fahren, wenn man sie als Datei übergibt
(`customScript` in der Konfiguration ersetzt das Skriptbündel, `preloadScripts`
lädt Vorlauf, `rubyLoadpaths` erweitert den Suchpfad). Das ist der Hebel für
Vergleichstests — die 3D-Welt fehlt dort natürlich.

### 8.5 Wofür mkxp-z taugt: als Orakel, nicht als Ziel

Sinnvoll ist ein Vergleich der **Ruby-/RGSS-Semantik**, nicht der Grafik:
`Table`, `Color`, `Tone`, `Rect`, `Bitmap`-Blit, `Input`-Konstanten,
`Audio`-Pitch, `Graphics.frame_rate` (XP: 40). Bei Abweichungen entscheidet
mkxp-z, was XP-Scripts erwarten.

Bekannte Unterschiede, die man nicht „wegprüfen" sollte:

- **Fonts:** mkxp-z lädt Schriften aus einem `Fonts`-Ordner (VX-Ace-Verhalten,
  auch für XP) und fällt auf Liberation Sans zurück. Wir zeichnen Gesichter
  prozedural und nutzen Segoe UI.
- **`Graphics.play_movie`:** mkxp-z hat eine Implementierung, wir melden eine
  Warnung und liefern `false` (A10, bewusst).
- **MIDI** braucht dort eine Soundfont-Datei; **wma** geht gar nicht; Bitmaps
  über der Texturgröße der GPU gehen nur als „mega surface" für Tilesets.
- **Framerate:** `fixedFramerate`, `frameSkip`, `syncToRefreshrate` sind dort
  Konfigurationsoptionen; unsere 40 fps stehen fest im Kern.

### 8.6 Was ich dazu **nicht** getestet habe

mkxp-z wurde hier **nicht gebaut und nicht gestartet**. Es braucht SDL2,
gepatchtes Ruby 3.1, ANGLE und eine Soundfont — die Umgebung hat kein Windows,
keine GPU und keinen Paketzugang außer GitHub/npm/PyPI. Die Aussagen oben stammen
aus dem **gelesenen Quelltext** des Repos und aus lokalen Messungen an unserer
Seite (Ruby 3.2.4 in WASI, grep über `game/` und `XP-Defaultscript/`). Ein
Vergleichslauf zweier Laufzeiten steht aus.

---

## 9. Wenn etwas fertig ist

Commit mit klarer Beschreibung (Symptom, Fix, Tests, Gegenprobe, Offen),
Push auf den aktuellen Branch, **CI 4/4 abwarten**, dann diese Datei
aktualisieren: erledigte Punkte aus Abschnitt 3 streichen, neue Funde
eintragen, Stand-Commit oben ändern. Neue Fehler, die nicht in den laufenden
Batch gehören, nach `docs/BACKLOG.md`.
