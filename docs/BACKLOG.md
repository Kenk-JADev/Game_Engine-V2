# Backlog — Rune3D (Engine + Editor)

Regel: **Kein wiederholtes Test-Rumprobieren.** Tritt ein Fehler auf, der nicht
sofort in der aktuellen Etappe behoben wird (oder dessen Ursache unklar ist),
wird er hier eingetragen — mit Symptom, Vermutung und Datei/Zeile. Der Eintrag
wird erst abgearbeitet, wenn er zur aktuellen Etappe passt oder der User es
verlangt. Behobene Einträge wandern nach unten in "Erledigt" (mit Etappe).

Format pro Eintrag:

```
### [Bereich] Kurzitel — STATUS (offen/erledigt)
- Symptom:
- Vermutung/Analyse:
- Betroffene Stellen:
- Gefunden in: (Etappe/Datum)
```

Bereiche: `Engine`, `Editor`, `Ruby`, `Tests`, `Werkzeuge`, `Doku`.

Die Arbeitsdatei für die nächste KI ist
[`HANDOFF_Naechste_KI.md`](HANDOFF_Naechste_KI.md): Stand, priorisierte
Auftragsliste, Testgrenzen und Windows-Nachprüfliste. Sie benennt auch drei
Karteileichen dieser Liste (F9-Registerkarte und F9-Scrollleisten sind seit B5
erledigt, der Splat-Weichübergang seit B7).

---

## Offen

### [Engine] Ingame-RGSS: offene Punkte — offen (B-6)
- Symptom: Der Ingame-Lauf über die XP-Defaultscripts ist gebaut und kopflos
  getestet, aber drei Stellen sind noch nicht am echten Fenster belegt.
- Vermutung/Analyse (je Punkt eigene Ursache):
  1. **Sichtprüfung fehlt.** `tools/rgss_ingame_test.rb` prüft die Naht mit
     Attrappen. Ob Tempo-Gefühl (0,9…6,2 m/s), Animationsmuster und
     Kamera-Nachlauf in 3D stimmen, zeigt erst der Live-Lauf
     (`docs/WINDOWS_RUBY_LIVE_TEST.md`-Muster, D3D11-WARP-Job).
  2. **Doppelter Spieler-Takt.** `XP::Scene_Map#update` ruft `$game_player.update`
     und `Game.update_map_step`. Solange der Main-Fiber (089) läuft, ist das
     genau ein Takt; fällt der Fiber weg, übernimmt `Game.update(dt)` den
     Karten-Schritt. Beide Wege sind durch den Frame-Merker
     (`@map_step_stamp`) getrennt, aber ein echter Mischbetrieb
     (Fiber stirbt mitten im Frame) ist nicht getestet.
  3. **Bewusst abweichend:** `XP::Game_Event`-Trigger (Kachelgleichheit in 022)
     laufen nicht, weil 3D keine Kacheln hat — Auslöser kommen aus der
     Engine (A10). Ein Projekt-Script, das `$game_player.check_event_trigger_*`
     erwartet, findet dort nichts.
- Betroffene Stellen: `game/engine/xp_ingame_bridge.rb`,
  `game/engine/xp_menu_bridge.rb`, `game/main.rb` (`update_map_step`,
  `xp_ingame_activity?`), `src/world/physics.cpp` (`push_input`).
- Gefunden in: B-6 (Ingame in 100 % RGSS).

### [Grafik] 3D-Optimierung: noch kein Modell-Cache — offen (C14)
- Symptom: `Renderer::clear_meshes` wirft bei jedem Kartenwechsel alle Meshes
  weg (auch die der Engine-Prefabs, die sich nicht ändern) und lädt sie neu.
- Vermutung/Analyse: Meshes sind an den GPU-Puffer gebunden; ein Cache müsste
  über `set_mesh_lod`/`add_model` einen Schlüssel (Datei + Optionen) und einen
  Besitzzähler bekommen. Ohne Cache ist der Kartenwechsel sichtbar langsamer.
  Ebenfalls offen: LOD-Distanz automatisch aus Modellgröße + Bildschirmhöhe,
  Occlusion-Culling.
- Betroffene Stellen: `src/gfx/renderer.cpp` (`clear_meshes`, `add_model`),
  `src/gfx/model_optimize.h`.
- Gefunden in: C14.

### [Editor] Diskriminierte Unions für MoveStep/ForceAction/Targets — offen (A7)
- Symptom: MoveStep, ForceAction und die Ziel-Angaben (Targets) zeigen weiter
  alle Felder gleichzeitig statt nur die der gewählten Variante.
- Vermutung/Analyse: ConditionalBranch (13 Arten) und ControlVariables
  (9 Quellen) sind seit A7 echte Unions (`ec_cond_field_visible`,
  `ec_variable_param_visible`, `ec_location_field_visible`); dasselbe Muster
  braucht es für die restlichen Varianten. Das Rücklesen von `conditional_branch`
  war zusätzlich falsch (las `kind` ins Namensfeld) und ist jetzt variantenscharf.
- Betroffene Stellen: `src/editor/event_command_settings.h`,
  `event_command_settings_win.h`, `event_form.h`.
- Gefunden in: Etappe 45, präzisiert in Etappe 48, teilbehoben in A7.

### [Editor] F9-Registerkarte zum Pflegen aller Schalter-/Variablennamen — offen (Etappe 45)
- Symptom: Namen werden aktuell je Befehl im Einstellfenster vergeben; eine
  zentrale Liste aller 999 Nummern zum Umbenennen fehlt.
- Vermutung/Analyse: `NumberedRegistry` + `database.json["switches"/"variables"]`
  sind vorhanden; eine F9-Registerkarte (Muster database_catalog) kann sie pflegen.
- Betroffene Stellen: `src/editor/database_catalog.h`, `editor_main.cpp` (F9),
  `src/editor/event_numbered_registry.h`.
- Gefunden in: Etappe 45.

### [Engine] Level-Up ohne Klassentabellen — bewusste Grenze (Runde 22)
- Symptom: Stufenaufstieg wächst prozentual (8 % HP/MP, 5 % je
  Angriffswert), XP rechnet dagegen aus `RPG::Class`-Kurven je Stufe.
  HP/MP werden dabei wie in XP nicht geheilt (nur das Maximum steigt).
- Vermutung/Analyse: Unsere `database.json` kennt nur Startwerte
  (`hp/mp/atk/def/spi/agi`), keine Klassen-/Parameterkurven; eine
  Kurventabelle wäre ein neues Datenformat (Editor-F9-Reiter).
- Betroffene Stellen: `game/engine/party.rb` (`level_up!`, `exp_for_level`),
  `game/data/database.json`, Editor-Datenbankdialog.
- Gefunden in: Runde 22 (D4 umgesetzt, Wachstum bewusst vereinfacht).
- Zweite bewusste Abweichung: Rune3D speichert **Gesamt-Exp** (alte
  Spielstände bleiben gültig), XP den Rest-Exp je Stufe; Schwelle ist
  `exp_for_level(level+1)`.

### [Editor] Issue-Scan prüft `if_self_switch`-Zweige nicht — erledigt (Runde 20)
- Symptom: Fehler in `then`/`else` von `if_self_switch` erscheinen im
  Editor-Issues-Dialog (F10) nicht, obwohl MapCheck sie findet.
- Vermutung/Analyse: `issues_scan_commands` in `editor_main.cpp`
  rekurtiert nur bei `if_switch`/`if_variable` (MapCheck tut es bei
  allen drei Typen); `ev_flatten` zeigt die Zweige dagegen korrekt an.
- Betroffene Stellen: `src/editor/editor_main.cpp`
  (`issues_scan_commands`, ~Zeile 1215).
- Gefunden in: Runde 16 (Z5, Recherche Issue-Scan).
- Fix: gemeinsame Regeln in `src/editor/event_rules.h`
  (`event_cmd_has_branches`, `event_cmd_uses_self_switch_letter`,
  `event_self_switch_letter_ok`); der Scan prüft jetzt beide Zweige von
  `if_self_switch` rekursiv und meldet ungültige Buchstaben (nicht A–D)
  bei `self_switch`/`if_self_switch`. Geprüft von
  `tools/editor_workflow_test.cpp` (4 Checks).

### [Tests/Editor] RGSS-Editor, Kartenmarker und Windows-Anzeige interaktiv prüfen — offen (Live)
- Die neuen F11-Zeilen-/Scroll-/DPI-Funktionen, NPC-/Event-Doppelklicks,
  das Rechtsklick-Startmenü und die EXE-Beschreibung sind implementiert.
  Automatisierung nutzt Modelle und synthetische Nachrichten mit WARP;
  Hardware-GPU, physische Maus, Fokus und Monitorwechsel sind nicht belegt.
- Eine isolierte Kopie mit `docs/WINDOWS_MAIN_LIVE_TEST.md` testen;
  tatsächliche Windows-Dateieigenschaften und Task-Manager-Anzeige notieren.
  Nicht durch ein CI-Grün als auf dem User-Rechner bestätigt ausgeben.
- Betroffene Stellen: `script_dialog_win.h`, `map_interaction.h`,
  `editor_main.cpp`, `build.ps1`, `tools/editor_ui_smoke.cpp`.

### [Tests/Ruby/Engine] Ruby-Start auf dem Zielrechner bestätigen — offen (Live)
- Symptom: Der User sah beim Editorstart `LoadError: cannot load such file -- json`.
  19x paketiert die zugehörige Stdlib und prüft den Start automatisiert mit
  WARP. Die Installation und Hardware des Users sind damit nicht geprüft.
- Eine neue vollständige Paketkopie bzw. einen aktuellen Build verwenden,
  eigene Projekte erhalten, Editortexturen und einen Spielstart interaktiv
  prüfen und Logs/Ergebnis gemäß `docs/WINDOWS_RUBY_LIVE_TEST.md` festhalten.
  Zusätzliche Gems/optionale native DLL-Abhängigkeiten sind nicht abgedeckt.
- Betroffene Stellen: `build.ps1`, `src/ruby/vm.cpp`,
  `tools/windows_runtime_smoke.ps1`, `tools/embedded_texture_test.cpp`.
- Gefunden in: User-Fehlermeldung nach 19w (2026-11-19).

### [Tests/Editor] Hauptfenster und Karten auf Windows interaktiv prüfen — offen (Live)
- Symptom/Status: Die 19w-Oberfläche mit Palette über Kartenbaum, Splitter,
  scrollbarem Inspektor, Toolbar und gezielten Kartenaktionen ist implementiert,
  aber noch nicht auf einem sichtbaren Windows-Desktop bedient worden.
- Vermutung/Analyse: Portable Geometrietests, Win32-Crosskompilierung und
  unsichtbare Controls können Fokus, Rendering, Monitordrehung/DPI, Tooltips
  und tatsächliche Rückfrage-/Mausabläufe auf Hardware nicht abschließend belegen.
- Betroffene Stellen: `src/editor/editor_main.cpp`, `main_layout.h`,
  `main_panel_win.h`, `main_tree_win.h`, `tools/json_test.cpp`,
  `docs/WINDOWS_MAIN_LIVE_TEST.md`. Schritte und Ergebnisse auf Zielrechner
  dokumentieren; eine Anleitung oder WARP ist kein bestandener Live-Test.
- Gefunden in: Etappe 19w (2026-11-19).

### [Editor] Hauptfenster-Aufteilung wird nicht gespeichert — offen (Bedienung)
- Symptom: Nach einem Neustart steht die Trennleiste wieder auf der
  Standardhöhe statt auf der zuletzt gewählten Position.
- Vermutung/Analyse: `wanted_map_height` ist nur Sitzungszustand; es gibt
  noch keine gespeicherten Benutzereinstellungen für das Hauptfenster.
- Betroffene Stellen: `src/editor/editor_main.cpp`, `src/editor/main_layout.h`.
- Gefunden in: Etappe 19w (2026-11-19).

### [Tests/Engine] Kampfsteuerung auf Windows interaktiv prüfen — offen (Live)
- 19v ergänzt zielgerichtete Items, gemeinsame HP-/MP-Werte, Esc-Routing und
  saubere Kampf-/Game-Over-Übergänge. Die Ruby-Tests nutzen native Attrappen;
  keine davon bedient das sichtbare Windows-Fenster oder eine Hardware-GPU.
- Mit isolierter Projektkopie Items, KO/Wiederbelebung, Flucht, Speichern,
  F5 und Event-Game-Over gemäß `docs/WINDOWS_BATTLE_LIVE_TEST.md` prüfen.
  Ergebnisse erst nach tatsächlicher Ausführung eintragen.
- Betroffene Stellen: `game/engine/{battle,party}.rb`, `game/main.rb`,
  `tools/{battle_state,encounter,runtime_boot}_test.rb`.

### [Engine] Menü deckt noch nicht alle XP-Szenen ab — offen (Feature-Fehlend)
- Stand 20b (Runde 24): Gegenstand (mit Zielwahl), Fertigkeit (Ansehen),
  Status, Speichern/Laden, Titel.
- Parteigesichter gibt es seit Runde 25 als prozedurale Flächen
  (`UI.gesicht`, Menü und Statusseite).
- Es fehlen: **Equip** (es gibt keine Waffen/Rüstungen in der Datenbank),
  Gesichter im Kampfstatus (dort weiterhin Textzeilen; die Spielstand-
  Vorschau zeigt sie seit A9), Quest-/Fortschrittsanzeige,
  Anwenden von Fertigkeiten außerhalb des Kampfes (XP erlaubt das
  ebenfalls nicht), `@@menu_index`-Gedächtnis (Rune3D startet immer bei 0).
- Betroffene Stellen: `game/main.rb` (`menu_items`, `update_menu_screen`,
  `draw_menu_screen`), `tools/menu_test.rb`.
- Gefunden in: Etappe 20b (Roadmap aus `docs/XP_VERGLEICH.md` §8).

### [Engine] `$game_party.steps` bleibt feiner als XP — offen (Bewusst)
- Seit Runde 26 zählen Zufallskämpfe pro Kachel (1 m, `Game::KACHEL_METER`).
  `$game_party.steps` und der Schritt-Sound hängen weiterhin am
  physischen Schritt (0,60 m, rennend 0,85 m); XP zählt `steps` pro
  Kachel. Wer `steps` in Scripts für Schaden/Erfolge nutzt, bekommt
  dadurch mehr Schritte als bei XP.
- Ein Karten-/Optionsfeld „Meter pro Kachel" gibt es bewusst nicht: eine
  Kachel ist in Rune3D 1 m (Terrain-Kachelgröße ist ein Materialwert).
- Betroffene Stellen: `game/main.rb` (`@step_dist`, `@kachel_dist`,
  `KACHEL_METER`), `docs/LOGIK_PRUEFUNG.md` (Encounter-Abschnitt).
- Gefunden in: Runde 26 (W aus der Logikprüfung, Teil W).

### [Engine] Mausblick nach Esc im Kampf — offen (Bedienung)
- Esc bricht im Kampf eine Auswahl ab oder versucht Flucht. Die native
  Hauptschleife gibt dabei zusätzlich immer den Mausfang frei; nach dem Kampf
  kann der Mausblick deshalb bis zur mittleren Maustaste ausgeschaltet bleiben.
- Die Absicht der globalen Esc-Mausfreigabe und eine kampfspezifische Lösung
  vor einer Änderung gemeinsam bewerten; das Verhalten ist in der Live-Test-
  Anleitung und in den Eingabeattrappen berücksichtigt, nicht interaktiv geprüft.
- Betroffene Stellen: `src/main.cpp`, `src/core/window.cpp`, `game/main.rb`,
  `tools/encounter_test.rb`, `docs/WINDOWS_BATTLE_LIVE_TEST.md`.

### [Engine] F9-Register ohne Spielwirkung — erledigt (B5), Restlücken offen
- Ursprüngliches Symptom: F9 pflegte seit Etappe 41 alle 13 XP-Register, aber
  `classes`, `weapons`, `armors`, `animations`, `tilesets` und `system` wurden
  nur gespeichert. Die Hinweiszeile sagte ausdrücklich "noch ohne Wirkung".
- erledigt (B5): `weapons`, `armors` und `classes` wirken. Eine Waffe zählt am
  Waffenplatz (nicht mehr am Datenfeld `kind`, das F9 als Waffenart pflegt),
  Rüstungen beachten ihren Platz (`shield/head/body` -> Rüstung, `accessory`
  -> Schmuck), die Klasse begrenzt die erlaubte Ausrüstung und ihre
  Kampfposition dämpft körperliche Treffer (100/85/70 %).
- erledigt (B5): `animations` steuert den Effekt in Kampf (XP 337) und Karte
  (XP 207) über `game/engine/animations.rb`. ✅ C13: auch das Bild wirkt —
  `sheet` (XP `animation_name`) wird als Textur-Partikel gezeichnet
  (`Animations.werte['sheet']` → `Effects.burst(texture:)` → `Gfx.box` mit
  roher UV); ohne gepflegte Farbe gilt Weiss, ohne geladene Textur bleibt der
  Effekt farbig.
- erledigt (B5): `system` wählt die Startparty und spielt Titel-/Kampfmusik,
  Game-Over-, Cursor- und Abbruch-Klang (`game/engine/system_settings.rb`).
- erledigt (B5): `tilesets` ist eine benannte Boden-Vorlage (`terrain.tileset`,
  sonst die erste Vorlage); `texture`/`tile` füllen die Lücken der Karte
  (`game/engine/tilesets.rb`).
- Restlücken: ein Vorlagen-Wähler in F7 (bisher wird `terrain.tileset` in der
  Karte gepflegt); die Textur-Partikel für `animations.sheet` sind seit C13
  erledigt. Die XP-Lernliste der
  Klasse ist seit A9-Nachzug in der Engine umgesetzt (`Party.lernen_bei_stufe`)
  und wird seit B5/B9 auch in F9 gepflegt (Feldtyp `Learnings`,
  „Stufe:Fertigkeit"-Paare). Die typisierte Schicht aus Etappe 40
  (`game/engine/rpg/`) zeigt das Zielmodell, ist aber nicht angeschlossen.
- Betroffene Stellen: `src/editor/database_catalog.h` (Register-Status),
  `game/engine/party.rb`, `game/engine/battle.rb`, `game/main.rb` (Menü),
  `game/engine/rpg/*` (Etappe 40), `game/engine/textures.rb`.
- Gefunden in: Etappe 41 (bewusste Grenze, damit die Editor-Etappe klein bleibt).

### [Editor] F9-Fenster hat keine Scrollleisten — offen (Bedienung/DPI)
- Symptom: Das Datenbankfenster ist jetzt 980x786 (96-DPI-Einheiten) und wird
  auf die Arbeitsfläche begrenzt. Auf kleinen Schirmen oder bei 150/200 %
  Skalierung können untere Bedienelemente (Speichern, Neu laden, Status)
  abgeschnitten sein; das Fenster ist nicht veränderbar und nicht scrollbar.
- Vermutung/Analyse: F6 löst das mit `event_layout.h` plus Scrollleisten und
  Fokus-Nachführung. F9 nutzt nur `event_layout_center`; eine gleiche
  Behandlung (Rand-Resize, Scrollbereich, Rad/Shift-Rad) steht aus.
- Betroffene Stellen: `src/editor/editor_main.cpp` (`open_database_dialog`,
  `database_proc`), `src/editor/database_layout.h`, `src/editor/event_layout.h`.
- Gefunden in: Etappe 41 (Geometry-Tests prüfen die Fläche, nicht den Schirm).

### [Tests/Editor] F9 mit 13 Registern auf Windows interaktiv prüfen — offen (Live)
- Registerkarten bei 1024x640 und 100/125/150/200 %, Registerwechsel mit
  offenen Eingaben, Auswahlfelder mit ungültigen und unbekannten Altwerten,
  JSON-Befehlsliste gemeinsamer Events, System-Einzeldatensatz, Dateikonflikt
  und das Zusammenspiel mit F2 ("Neu laden") prüfen.
- Anleitung und Abhakliste: `docs/ETAPPE_41_F9_DATENBANK.md`. Portable Tests
  und eine Windows-Zielkompilierung sind kein GUI-/DPI-/Hardwaretest.
- Betroffene Stellen: `src/editor/editor_main.cpp`, `database_catalog.h`,
  `database_layout.h`, `database_form.h`, `tools/json_test.cpp`.
- Gefunden in: Etappe 41.

### [Editor] Weitere Dialoge am RPG Maker XP orientieren — offen (Design)
- Symptom/Wunsch: Das Hauptfenster wurde in 19w als erster Bereich am
  Screenshot-Vorbild ausgerichtet; die Datenbank F9 folgte in Etappe 41
  (13 Registerkarten, Liste links, Formular rechts). Projekt-, Event-,
  Material-, Tileset- und Script-Dialoge sind weiter im alten Aufbau.
- Vermutung/Analyse: Jeder Bereich braucht eine eigene Funktions-/Datenprüfung;
  vorhandene 3D-Funktionen, kleine Fenster und hohe DPI bleiben zu beachten.
- Ideen aus den Screenshots: Datenbank mit Kategorien, Liste und Formular;
  F6 mit Seitenreiter und strukturierter Befehlsliste; Projekt mit Titel und
  Speicherort; Material-/Grafikauswahl sowie Scriptliste mit Zeilennummern
  und Syntaxhervorhebung. Nicht implementierte Inhalte nicht als fertig zeigen.
- Betroffene Stellen: Projekt-, F6-, F9-, Material-, Tileset- und Script-
  Dialoge in `src/editor/`.
- Gefunden in: User-Screenshots des RPG Maker XP; Priorität für die nächste
  Etappe noch mit dem User abstimmen.

### [Tests/Editor/Engine] Material-Dateischutz auf Windows breit prüfen — offen (Live)
- 19q implementiert handle-relative Materialzugriffe, Größen-/UTF-8-/JSON-
  Grenzen, bytegenauen Konfliktvergleich und einen nichtdestruktiven
  Sicherungs-/Rename-Commit; F3/F7 erhalten unbekannte Daten und alte RGBA.
  Geöffnete Projektverzeichnisse bleiben bis zum Wechsel gebunden.
- Offene Grenzen: Backup und Promotion sind kein atomarer Namensaustausch;
  nach Absturz oder blockierter Wiederherstellung kann `.rune-*.bak` bleiben.
  Seit 19s nutzen Karten/F9 ein ähnliches, separat getestetes Verfahren;
  andere Projektdateien sind nicht pauschal geschützt. Die CI-Tests ersetzen
  keine Tests auf Netzlaufwerken, anderen Dateisystemen, bei
  Stromausfall oder in der interaktiven GUI. Sicherungskopien nutzen.
- Automatisierung: Windows-2022-CI für Commit `776044d`, Lauf 45162482261:
  `tools/material_test.cpp` 57 Prüfungen/0 Fehler (Handle-/Reparse-/Race-
  Fälle), Ruby-Suite 27/0 einschließlich `tools/tex_import_test.rb` im
  isolierten WIC-Projekt. Interaktive Anleitung: `docs/WINDOWS_MATERIAL_LIVE_TEST.md`.
- Betroffene Stellen: `src/core/project_assets_win.h`,
  `src/editor/material_document.h`, `src/editor/editor_main.cpp`,
  `game/engine/textures.rb`, `src/ruby/vm.cpp`.

### [Tests/Engine] Projekttextur-Wechsel grafisch validieren — offen (Live)
- 19q trennt Basis-/Projekt-Slots, räumt F5/Projektwechsel/Atlas/Terrain ab
  und lässt Prefabs Namen dynamisch auflösen. Das vermeidet das zuvor
  beobachtete Behalten fremder Namen und Überschreiben der Basis-Slots.
- Windows-2022-CI für Commit `776044d`, Lauf 45162482261: Der D3D11-WARP-
  Test rendert Pixel und Atlas-Terrain (34/0); ein zweiter Test verwendet
  eingebettetes Ruby, echte Projektdateien, A→B→A und WARP-Pixel (19/0).
  Beide nutzten damals Software-Rendering und den Load-Pfad der gewählten
  Ruby-Installation. Seit 19x prüft `-WarpTest` eine isolierte Ruby-Kopie;
  Hardware-GPU, Bedienung und vollständige Abläufe bleiben am Zielrechner offen.
- Betroffene Stellen: `src/gfx/renderer.*`, `game/engine/textures.rb`,
  `tools/renderer_warp_test.cpp`, `tools/embedded_texture_test.cpp`,
  `docs/WINDOWS_MATERIAL_LIVE_TEST.md`.

### [Tests/Editor/Engine] Unicode-Pfade interaktiv und Langpfade prüfen — offen (Live)
- 19r stellt die gezielten Projekt-/Kartenpfade auf UTF-8 intern und
  strikte Windows-W-Grenzen um. Die Windows-CI (Commit `ae0cfe6`, Lauf
  45169345662) prüft auch Zeichen außerhalb der aktiven Codepage: Pfadtest
  28/0, eingebettetes Ruby/WARP 28/0, WARP 36/0, Material 57/0 und Ruby
  27/0 einschließlich echter kopierter Editor-CLI für den WIC-Import.
- Offen: tatsächliche GUI-Projektwahl, F9, Kartenbearbeitung, F4 mit dem
  echten Spiel und F12 in einer Unicode-Installation auf einem Zielrechner;
  außerdem DPI/Hardware-GPU. Der Kindprozess-Test ist **nicht** Rune3D.exe,
  WARP ist Software, der Ruby-Test betätigt weder F5 noch den Launcher.
  Anleitung und sichere Testkopie: `docs/WINDOWS_MATERIAL_LIVE_TEST.md`.
- Keine allgemeine Langpfad-Zusage: Der Test einer langen Kartenkomponente
  verwendet explizit `\\?\`; Dialoge, Ruby und alle Windows-Versionen/
  Dateisysteme sind damit nicht allgemein abgedeckt. Die Unicode-Umstellung
  allein war kein Dateischutz; 19s ergänzt den gezielten Karten-/F9-Schutz.
  Sicherungskopien nutzen und die Grenzen des Verfahrens beachten.
- Betroffene Stellen: `src/core/win_path.h`, `src/editor/editor_main.cpp`,
  `src/ruby/vm.cpp`, `tools/windows_path_test.cpp`, Live-Anleitung.
- Gefunden in: 19r (2026-11-19).

### [Tests/Editor] Karten-/F9-Dateischutz interaktiv und auf weiteren Dateisystemen prüfen — offen (Live)
- 19s schützt den bestätigten Stand mit Handle-Identität und erneutem
  Bytevergleich unter Windows-Schreib-/Löschsperre. Automatisiert: Windows-
  CI `6a3b8e1`, Lauf 45175342986, 58/0 einschließlich Dialog-Callbacks,
  Konkurrenz, Sicherungsnamen und Unicode. Das ist kein GUI-End-to-End-Test.
- Offen: echte Editor-/F9-Bedienung, Abbruch/Ja während externer Änderungen,
  Fremdhandles und Wiederherstellungsmeldungen am Zielrechner; Anleitung in
  `docs/WINDOWS_MATERIAL_LIVE_TEST.md`. Backup/Promotion ist kein atomarer
  Namensaustausch; `.rune-*.bak`/`.tmp` nach Absturz oder Fehlern prüfen.
- Tests decken nicht alle Netz-/anderen Dateisysteme, Schreibzugriffe über
  bereits bestehende Speicherabbildungen, Stromausfall oder Metadaten-/ACL-
  Erhalt ab. Reparsepunkte und Hardlinks werden abgelehnt. Backups nutzen.
- Betroffene Stellen: `src/editor/document_store_win.h`, `editor_main.cpp`,
  `src/core/project_assets_win.h`, `tools/document_store_test.cpp`.

### [Tests/Editor] F4 mit zwei Karten interaktiv prüfen — offen (Live)
- 19u übergibt die ausgewählte Karten-ID; automatisierte Tests prüfen einen
  echten Windows-Kindprozess mit Testtreiber und den echten Ruby-Bootstrap
  mit nativen Attrappen. Keiner dieser Tests bedient RuneEditor und Rune3D
  gemeinsam durch die sichtbare Windows-/D3D-Oberfläche.
- Auf einem Zielrechner mit zwei unterschiedlichen Karten, Unicode-Namen,
  F4, F5, Dateikonflikten, Titel-/Projektwechsel und Hardware-GPU gemäß
  `docs/WINDOWS_MATERIAL_LIVE_TEST.md` prüfen; nicht als bestanden markieren,
  bevor er tatsächlich ausgeführt wurde.
- Der Spielprozess ist keine Sandbox oder Dateischnappschuss: Spielstände,
  `last_played` und Scripts nutzen reguläre Projektdateien. Die Karte wird
  nach dem Editor-Speichern vom Spiel separat gelesen; externe Änderungen
  zwischen diesen Schritten sind nicht ausgeschlossen.
- Betroffene Stellen: `src/editor/{editor_main.cpp,playtest_win.h}`,
  `src/core/win_project_cli.h`, `src/main.cpp`, `game/{main.rb,engine/data.rb}`.

### [Engine] Kampf-Grundgerüst deckt noch nicht alles ab — offen (Feature-Fehlend)
- Stand 20a (Runde 23): Rundenkampf mit Angriff, Fertigkeiten (Schaden/
  Heilung/Buff, MP-Kosten), gezielten Heil-/Manaitems, Flucht, Zuständen
  (Gift/Brand/Regeneration/Wut/Schutz mit Dauer und Werte-Boni),
  Sieg/Niederlage/Exp-Level-Up/Gold/Drops, Gegner als 3D-Kästen mit
  HP-Balken.
- Es fehlen u. a.: Gegner-Fertigkeiten und Gegner-KI jenseits „Angriff auf
  zufälligen Helden", Schlaf/Stille/Paralyse und Sperr-Regeln, Heilung von
  KO-Helden per Fertigkeit, Elemente/Erfolgsraten, Skill-Bedingungen
  (XP: Skill-Guards), F9-Reiter für `skills`/`states` (nur JSON),
  Formationen/Positionen, Kampf-Hintergrundmusik/-Hintergrundbild,
  Kampftagebuch-Fenster zum Wegklicken. Zufallskämpfe beim Laufen sind
  seit 19l erledigt (siehe Erledigt-Eintrag 19l).
- Betroffene Stellen: `game/engine/battle.rb`, `docs/architecture.md` (19i).
- Gefunden in: Etappe 19i (Roadmap aus 19e, XP-Defaultscript als Referenz).
### [Engine] `Graphics.play_movie` ohne Video-Backend — offen (bewusste Grenze, A4)
- Symptom: `Graphics.play_movie("intro.avi")` gibt `false` zurück, warnt im Log
  und meldet ins Issue-Backlog (F10). Es wird nichts abgespielt.
- Vermutung/Analyse: Der Mixer (`src/core/sound.cpp`) spielt nur PCM, das
  Grafik-Backend kann Einzelbilder. Ein Video-Pfad braucht Demux + Decoder
  (z. B. Theora/WebM) und einen Frame-Upload pro Bild - eigenes Vorhaben.
  Bis dahin ist die Meldung ehrlicher als ein stilles No-Op.
- Betroffene Stellen: `game/engine/rgss.rb` (`Graphics.play_movie`),
  `src/core/sound.cpp`, `src/gfx/`.
- Gefunden in: A4 (RGSS-Rest-API).

### [Engine] RGSS-Schicht deckt noch nicht alles ab — offen (Feature-Fehlend)
- Stand 20a: `$data_skills`/`$data_states` ergänzt; `$game_*` komplett inkl.
  `$game_temp`, `$data_actors/items/skills/states/system`
  (Hashes mit String-IDs), `Sprite/Window/Viewport/Bitmap` (über die UI-
  Primitive), `$scene` mit `Graphics.scene_update`, `$game_player.passable?`
  echt (Kartengrenzen + Geländestufe) - siehe Erledigt-Eintrag 19h.
- A2/A4 erledigt: `Graphics.width/height`, `Input.update`/`repeat?`,
  `Audio.*_pos`, `$game_party`-Bestandsnamen, `$game_player.moving?`/
  `screen_x/y`, `$game_map.passable?`/`tile_id`/`terrain_tag`,
  `$game_screen.start_flash`/`start_shake`/`pictures`,
  `$game_temp.message_text`-Warteschlange, `$game_troop`/`$game_battle`.
- Es fehlen weiterhin: `Tilemap`/`Plane` (3D-Terrain ersetzt Kachel-Ebenen),
  Bitmap aus Dateien laden (nur Farbe/Text-Merker), Viewport-Clipping,
  Sprite-Tonwerte (tone), Marshal-Format (bleibt JSON), Audio-Pitch,
  visuelle `Graphics.freeze/transition`;
  seit 19h.2 zusätzlich: Screen-Tonwerte/Flash/Shake ohne Renderer, Timer
  ohne HUD-Anzeige, change_graphic/opacity/blending-Schritte wirkungslos.
  `passable?` ist seit 19k.3 vollständig (Block-Zonen + Objekt-Kollision
  über `Passage`) - erledigt, siehe Erledigt-Eintrag 19k.3.
- Betroffene Stellen: `game/engine/rgss.rb`, `game/engine/graphics.rb`,
  `docs/architecture.md` (19e/19h).
- Gefunden in: Etappe 19e (User-Vorgabe „RGSS wie RPG Maker XP Online-Hilfe").
### [Editor] Platzier-Editor: komplexe NPC-Befehle und 3D-Picking — offen (Ausbau)
- Stand 19n: F5 bearbeitet NPCs, Schild-Events und Objekte mit X/Y/Z,
  Wegpunkten und einfachem Text. Zusätzliche NPC-Befehle bleiben erhalten,
  sind aber nicht vollständig in der GUI editierbar. Seit 19y öffnet ein
  Doppelklick auf den Marker die gezielte Bearbeitung; direktes Ziehen von
  NPCs/Schildern im 3D-Viewport fehlt weiterhin. F5 bietet numerische Felder.
- Y ist ein Bodenversatz für die Darstellung; NPC-Kollision und Event-
  Reichweite sind weiterhin XZ-basiert (keine vertikale Trennung).
- Betroffene Stellen: `src/editor/placement_dialog.h`, `game/engine/npc.rb`,
  `game/engine/event.rb`, `game/main.rb`.
- Gefunden in: Etappe 19n.

### [Engine] Parallele Events blockieren NPC-Logik — teilweise erledigt (Runde 20)
- Symptom: Ein laufendes `parallel`-Event hält die NPC-Bewegung an, solange der Interpreter damit beschäftigt ist.
- Vermutung/Analyse: Single-Interpreter-Engine (Design seit 17d); kein Hintergrund-Thread vorgesehen.
- Betroffene Stellen: `game/main.rb` (Event-Schleifen), `game/engine/interpreter.rb`.
- Gefunden in: Etappe 18f (dokumentierte Einschränkung).
- **Erledigt (Runde 20, Z8/D3):** Seitenbedingungen, NPC-Bewegung und
  NPC-Kollision laufen jetzt auch bei laufendem Interpreter (Text/Wahl/Zahl/
  `wait`) — XP-Verhalten. Geprüft von `tools/encounter_test.rb`.
- **Offen bleibt:** parallele Events können nicht *während* eines Textes
  laufen (ein Interpreter, `Interpreter#start` verweigert). XP gäbe jedem
  `parallel`-Event einen eigenen Interpreter; das braucht pro Event einen
  eigenen Zustand samt Fenster-/Effekt-Zuordnung (Neubau von
  `interpreter.rb` + `main.rb`, nicht nur eine Schleifen-Umstellung).

### [Engine] Splat-Böden ohne Weich-Übergang — offen
- Symptom: Jedes Terrain-Quad zeigt genau eine Textur; harter Rand zwischen Splats.
- Vermutung/Analyse: Quad = eine Atlas-Zelle; Weightmap/Blend wäre Neubau im Shader.
- Betroffene Stellen: `src/gfx` (Terrain-Shader), `Terrain::generate_splat`.
- Gefunden in: Etappe 18d.

### [Engine] `terrain.tile` wirkt im Splat-Pfad nicht — offen
- Symptom: Kachelgröße aus dem Tileset-Dialog gilt nur im Ein-Textur-Pfad.
- Vermutung/Analyse: Splat-UVs nutzen Atlas-Zellen mit fester Skalierung 1.
- Betroffene Stellen: `Renderer::update_atlas`, `Terrain::generate_splat`.
- Gefunden in: Etappe 18d.

### [Editor] Undo/Redo deckte nur Objekte ab — erledigt (Runde 19, Z8/T)
- Symptom: Strg+Z/Y betraf nur das `objects`-Array; Splat-Flächen, NPC-/Schild-Platzierungen, Event-/Seiten- und DB-Änderungen waren nicht rückholbar.
- Vermutung/Analyse: Undo-Stapel snapshottete nur `objects`; für Events/Splats fehlte ein zweiter Stapel oder ein gemeinsamer Karten-Snapshot.
- Fix: gemeinsamer Karten-Schnappschuss (`g.map_root` als JSON, Cap 50) mit `restore_map_snapshot()`; Push-Orte in F6, F5, Karten-Eigenschaften, Berg-/Boden-Pinsel, F7 und Kartenbaum-Umbenennen (`push_undo_text` nur bei Erfolg).
- Betroffene Stellen: `src/editor/editor_main.cpp` (`push_undo`, `restore_map_snapshot`, Event-/Platzier-/Tileset-Dialog), `src/editor/placement_dialog.h`.
- Gefunden in: Etappen 17c/18d/18g; behoben in Runde 19.
- **Bewusste Grenzen:** Karten anlegen/löschen und F2/F5-Dateitransaktionen sind Dateioperationen; der Projektstart (`system.json`) liegt außerhalb der Karte.

### [Editor] Statusleisten-/Textinhalte per SendMessage von außen nicht lesbar — offen (Test-Wissen)
- Symptom: `SB_GETTEXTW` (WM_USER+13 = 0x40D, nicht 0x40E!) über Prozessgrenzen stürzt den Editor ab.
- Vermutung/Analyse: WM_USER+-Meldungen werden nicht gemarshallt; der Zeiger zeigt in den fremden Adressraum.
- Betroffene Stellen: Live-Tests dürfen Statusbar nicht lesen — nur Log-Einträge + Prozessleben nutzen.
- Gefunden in: Etappe 18a.

### [Editor] Drag&Drop-Import per Skript nicht injizierbar — offen (Test-Wissen)
- Symptom: WM_DROPFILES ist eine Shell-Operation und lässt sich nicht per SendMessage simulieren.
- Vermutung/Analyse: Nur manüller Test oder editor.log-Vermerk ("Drag&Drop: N Textur(en) importiert").
- Betroffene Stellen: `log/live18a.ps1`-Ansatz.
- Gefunden in: Etappe 18a.

### [Ruby] `vk_from_name` lückenhaft — offen
- Symptom: Einige Key-Namen (z. B. 'lwin') fehlen in der Tabelle der Ruby-Bindings.
- Vermutung/Analyse: Tabelle in `src/ruby/vm.cpp` einfach erweitern, wenn gebraucht.
- Betroffene Stellen: `src/ruby/vm.cpp`.
- Gefunden in: Handoff-Notiz.

### [Tests] F12-Screenshot nur per echter Eingabe (GetAsyncKeyState) — offen (Test-Wissen)
- Symptom: `PostMessage(WM_KEYDOWN, VK_F12)` löst keinen Screenshot aus; es entstehen keine `log/editor_shot_*.bmp`.
- Vermutung/Analyse: `handle_shortcuts()` fragt `GetAsyncKeyState(VK_F12)` ab — Nachrichten-Injektion ändert den Tastaturzustand nicht. Lösung: `[EdClick]::Key(0x7B)` aus `tools/edclick.psm1` (SendInput).
- Betroffene Stellen: `src/editor/editor_main.cpp` (`handle_shortcuts`), Live-Tests.
- Gefunden in: Etappe 18i.

### [Werkzeuge] PowerShell-Rewrites zerstören Umlaute in C++-Quellen — offen (Fallstrick)
- Symptom: `Get-Content -Raw` + `Set-Content -Encoding utf8` liest CP1252 → Doppelkodierung ("Ã¼") + BOM.
- Vermutung/Analyse: NIE PowerShell-String-Bastelei an Quellen; Reparatur per `tools/repair_mojibake.rb`, Scan per `tools/scan_mojibake_bytes.rb`.
- Betroffene Stellen: alle C++-Dateien mit Umlauten.
- Gefunden in: Etappe 18c.

### [Editor] Kein Weich-Übergang/Autotiles für Böden — offen (Feature-Fehlend)
- Symptom: Boden-Kanten hart; Autotile-Logik fehlt.
- Vermutung/Analyse: hängt am Splat-System (siehe oben).
- Betroffene Stellen: Terrain-Shader, Tileset-Dialog.
- Gefunden in: Handoff-Kandidatenliste.

### [Editor] Eigenschaften-Bereich: Leerraum unter „Übernehmen" ungenutzt — offen (UX)
- Symptom: Unter dem Übernehmen-Button bleiben ~50 px leer, während Objekt-Infos (Typ, Material-Herkunft, Anzahl Splats) fehlen.
- Vermutung/Analyse: Platz für ein Info-Label (Prefab-Typ + Materialstatus) oder Buttons „Objekt löschen"/„Kopieren".
- Betroffene Stellen: `src/editor/editor_main.cpp` (Gruppenbox `IDC_GRP_PROPS`, `layout_children`).
- Gefunden in: Etappe 18i (Screenshot-Review).

### [Editor] Spaltenbreiten nicht per Maus verstellbar — offen (UX)
- Symptom: Links/rechts wachsen nur automatisch; wer die Objektliste breiter will, kann sie nicht ziehen.
- Vermutung/Analyse: Splitter zwischen Viewport und Spalten; `left_w`/`right_w` würden zu Zustandswerten (Merken in `last_project.txt`-Nachbarschaft oder eigener Ini).
- Betroffene Stellen: `src/editor/editor_main.cpp` (`layout_children`), WM_LBUTTONDOWN im Hauptfenster.
- Gefunden in: Etappe 18i (Screenshot-Review).

### [Editor] „Auswählen"/„Drehen (R)" bei 1024 px knapp — offen (UX)
- Symptom: Bei Mindestbreite sind die zwei Spaltenbuttons 95 px breit; „Auswählen" passt nur knapp.
- Vermutung/Analyse: Entweder diese Zeilen ebenfalls vollbreit (kostet 36 px Höhe) oder Icons statt Text.
- Betroffene Stellen: `src/editor/editor_main.cpp` (`tool_row`-Aufrufe 0/1).
- Gefunden in: Etappe 18i.

### [Engine/Editor] MapCheck (Ruby) und issues_scan_map (C++) sind zwei Implementationen — offen (Sync-Pflicht, seit 19j maschinell bewacht)
- Symptom: Befehlsliste, Trigger, Vergleichsoperatoren und Bedingungen stehen
  zweimal im Code: `MapCheck::CMD_TYPES`/`TRIGGER`/`VERGLEICH` (Ruby, 19a) und
  `ISSUE_CMD_TYPES`/`EV_TYPES`/`EV_TRIGGERS`/`EV_OPS` (C++, 18f/18h).
- Vermutung/Analyse: Der Editor kann kein Ruby-Modul laden (eigenes Programm ohne
  Engine), das Spiel kein C++. Eine gemeinsame Quelle wäre eine JSON-Datei
  (z. B. `game/data/befehle.json`), die beide Seiten lesen — Kandidat für eine
  eigene Etappe, bis dahin gilt die Doppel-Pflege.
- Seit Etappe 19j bewacht `tools/sync_test.rb` die Doppel-Pflege maschinell:
  EV_TYPES/ISSUE_CMD_TYPES/EV_TYPE_LABELS/Enum EvType gegen
  MapCheck::CMD_TYPES, Trigger/Operatoren/Wetter/Self-Switches/Effekte und
  die when-Listen des Interpreters. Eine vergessene Seite kippt den Test.
- Betroffene Stellen: `game/engine/mapcheck.rb`, `src/editor/editor_main.cpp`
  (`ISSUE_CMD_TYPES`, `issues_scan_map`), `src/editor/event_form.h` (`EV_TYPES`), `tools/sync_test.rb`,
  `game/engine/interpreter.rb`.
- Gefunden in: Etappe 19a.

### [Tests] Live-Tests (Fenster-Injektion) laufen nicht in CI — offen (Test-Wissen)
- Symptom: `tools/edclick.psm1` und `log/live*.ps1` brauchen einen
  interaktiven Desktop und die Ziel-GPU; das leistet die CI nicht.
- Vermutung/Analyse: CI prüft zusätzlich zu Logik und Windows-Build auch
  WARP mit unsichtbarem Fenster, Atlas-Pixeln und einem eingebetteten
  Ruby-Texturtest. Das ersetzt keine interaktive Hardwareprüfung der
  vollständigen Anwendung (F12-Screenshot, `edclick`). Insbesondere bleiben
  Dialog-/DPI-Tests für F6, Objektformular/F2/F5/F7/F9 und die tatsächliche
  Atlas-/Splat-Darstellung im Editor und Spiel offen (siehe Handoff).
- Betroffene Stellen: `.github/workflows/ci.yml`, `tools/edclick.psm1`.
- Gefunden in: Etappe 19a.

### [Editor] editor_main.cpp ist eine einzige Datei mit ~9400 Zeilen — offen (Struktur)
- Symptom: Fenster, Dialoge, Kartenmodell, Undo, Scan und Rendering in einer
  Datei; `lint_repo.rb` meldet sie als „Kandidat zum Aufteilen".
- Vermutung/Analyse: Aufteilen ist ohne lokalen Compiler riskant, seit 19a aber
  abgesichert (der Windows-Job kompiliert bei jedem Push). Sinnvolle Schnitte:
  `editor/dialogs_*.cpp`, `editor/map_model.cpp` (Objekte/Undo/JSON-Zugriff),
  `editor/issues_scan.cpp`. Dabei könnte der Karten-Scan auf dieselben Regeln
  wie `MapCheck` gezogen werden (siehe Sync-Pflicht oben).
- Betroffene Stellen: `src/editor/editor_main.cpp`, `build.ps1`
  (`$EditorExcludes`/`Get-ChildItem -Recurse` nimmt neue Dateien automatisch mit).
- Gefunden in: Etappe 19a (Lint-Info).

### [Doku] Keine Lizenz und kein Beitragshinweis im Repo — offen (Frage)
- Symptom: Es gibt `README.md` (19a), aber keine `LICENSE` und keine Regeln für
  Fremdbeiträge; im README steht deshalb auch nichts zur Weitergabe.
- Vermutung/Analyse: Entscheidung des Eigentümers nötig (privat behalten, MIT,
  GPL…). Solange nichts gewählt ist, bleibt alles beim Status quo.
- Betroffene Stellen: Repo-Wurzel, `README.md`.
- Gefunden in: Etappe 19a.

### [Engine/Editor] Titel-BGM/-Grafik aus system.json nur angedeutet — offen (AB-Rest)
- Symptom: `enter_title!` (`game/main.rb`) liest ein optionales
  `system.json`-Feld `title_bgm` (Fallback: `musik`); ein Feld für eine
  2D-Titelgrafik existiert nicht (Titelbild ist die 3D-Kulisse). Ob der
  Editor-Systemdialog beim Speichern fremde Zusatzschlüssel erhält, ist
  nicht geprüft.
- Vermutung/Analyse: Der Editor schreibt system.json aus bekannten
  Feldern neu → `title_bgm` geht verloren, sobald man den Systemdialog
  öffnet und speichert.
- Betroffene Stellen: `game/main.rb` (`enter_title!`),
  `src/editor/editor_main.cpp` (Systemdialog), `game/data/system.json`.
- Gefunden in: Runde 12 (Scene_Title, AB-Punkt 2).

### [Editor/Ruby] Zwei Anlagepfade für neue Projekte — offen (Redundanz)
- Symptom: `Project.create` (Ruby) und `create_project` (C++) bauen
  dasselbe Projektgerüst; seit Runde 12 inhaltlich synchron (Slug,
  `welt01`, Mini-Datenbank), aber doppelt gepflegt.
- Vermutung/Analyse: Der Ruby-Pfad dient Tests/Referenz, der C++-Pfad
  dem Editor; Konsolidierung erst, wenn eine gemeinsame Spezifikation
  (z. B. JSON-Template oder Werkzeug) existiert.
- Betroffene Stellen: `game/engine/project.rb`, `src/editor/editor_main.cpp`.
- Gefunden in: Runde 12 (Y4-Nachgang).

## Erledigt

### [CI] Speicherfenster/Titel lasen echte Marshal-Dateien — erledigt (B-6)
- Symptom: Der Ruby-Engine-Job war auf CRuby rot („82 OK, 5 fehlgeschlagen“),
  ruby.wasm aber grün; gemeldet wurden `EOFError` in `Window_SaveFile`, im
  Main-Script `089 - Main` und in vier Fiber-Checks.
- Ursache (zwei Stellen, gleiche Wurzel): XP 045 liest im Konstruktor
  `Save1.rxdata` per `Marshal.load`, XP 070 entscheidet „Fortsetzen“ über
  `FileTest.exist?("Save1.rxdata")`. Im Repo liegt seit `2019f4d` eine 28 Byte
  große, abgebrochene `Save1.rxdata`; ruby.wasm hat kein Dateisystem und sah
  das Problem nie.
- Fix: `XPSaveFileWindow` baut das Fenster selbst (Initialisierer der direkten
  Oberklasse, Maße/Felder wie XP 045, Slot-Info aus `Game_FileSystem`);
  während `XP::Scene_Title#main` beantwortet eine `FileTest`-Probe die Frage
  „gibt es `SaveN.rxdata`?“ aus den Projekt-Slots (nur in diesem Block, per
  Flag). Zusätzlich `XP::Game.method_missing` → `::Game` (Projekt-Scripts
  laufen im XP-Namensraum).
- Tests: `tools/rgss_ingame_test.rb` (Attrappe erbt wie XP von `Window_Base`
  und wirft absichtlich `EOFError`; neuer Abschnitt 5c für die Titel-Probe),
  `tools/xp_submenu_test.rb` (kaputte `Save1.rxdata`).
- Betroffene Stellen: `game/engine/xp_menu_bridge.rb`,
  `game/engine/xp_ingame_bridge.rb`, `game/engine/xp_boot.rb`.
- Gefunden in: B-6 (CI-Lauf 47841619961), behoben mit `7d718c7`, `339d7f3`,
  `bdad829`.

### [Editor] Hilfe-Fenster ließ sich ziehen, aber der Inhalt blieb stehen — erledigt (P1 3.1)
- Symptom: Das Hilfe-Fenster hat `WS_THICKFRAME`, `help_proc` behandelte aber
  kein `WM_SIZE`. Ziehen am Rand vergrößerte nur den Rahmen; die Inhalte
  blieben auf dem 720x520-Entwurf.
- Fix: `help_layout.h` rechnet alle Control-Flächen aus der Clientgröße
  (`help_layout`, 96-DPI-Einheiten, Mindestgröße 480x280). `help_dialog_win.h`
  setzt sie bei `WM_SIZE` neu (`help_layout_apply`) und begrenzt das Ziehen
  über `WM_GETMINMAXINFO`. Beim Erzeugen werden die Außenmaße jetzt mit
  `AdjustWindowRectExForDpi` aus der Clientgröße bestimmt, statt Rahmen und
  Titel von den 720x520 abzuziehen. Suchzeile/Trefferzahl, Dialogspalte und
  Knopfreihe wachsen mit; der Entwurf 720x520 liefert exakt die alten Kanten.
- Betroffene Stellen: `src/editor/help_layout.h`,
  `src/editor/help_dialog_win.h`, `tools/help_context_test.cpp`.
- Tests: `help_context_test` prüft Entwurf, Mindestgröße, große Fläche,
  Überlappungen und den WM_SIZE/GETMINMAXINFO-Vertrag.
- Gegenprobe: künstlich aufgeblähte Inhaltshöhe in `help_layout` → 5 Prüfungen
  rot (Entwurf, Mindestgröße, Begrenzung, große Fläche, Überlappung), danach
  zurückgebaut.
- Offen: Windows-Sichtprüfung bei 100/125/150/200 % und echtes Randziehen.
  Die DPI-Umschaltung selbst ist in P1 3.2 erledigt (nächster Eintrag).

### [Editor] Neue Dialoge wuchsen bei DPI-Wechsel nicht mit — erledigt (P1 3.2)
- Symptom: Hilfe, Verlauf, Farben, Erststart und Playtest-Optionen wurden nur
  zur DPI des Hauptfensters erzeugt (`ui_px`) und hatten kein
  `WM_DPICHANGED`. Bei Monitorwechsel/System-DPI blieben Kinder, Font und
  Tooltip-Breite auf der alten DPI. Die Schrittknöpfe des Erststarts waren
  24 statt 28 hoch; die Fenster wurden teils mit Clientmaßen statt Außenmaßen
  erzeugt, wodurch unten Controls abgeschnitten wurden.
- Fix: `dialog_layout.h` bündelt `DIALOG_BUTTON_HEIGHT = 28`,
  `dialog_scale/rescale` und `dialog_outer_size`. `dialog_win.h` (dünne
  Win32-Schicht) rechnet `AdjustWindowRectExForDpi`, skaliert direkte Kinder,
  tauscht einen fensterlokalen Font und übernimmt das vorgeschlagene
  Fensterrechteck. Alle fünf Fenster behandeln `WM_DPICHANGED` und werden mit
  Außenmaßen erzeugt. `tooltip_win.h` setzt `TTM_SETMAXTIPWIDTH` über
  `tooltip_apply_dpi`/`tooltip_update_dpi` bei jedem DPI-Wechsel neu. Der
  Erststart nutzt Zeilenabstand 92, 38 hohe Hinweise und Knopfreihe 410/28
  ohne Überlappung. Hilfe listet lange Einträge in 260 statt 220 Einheiten;
  die zweizeiligen Hinweise in Farben/Verlauf sind 38 statt 30 hoch.
- Weitere Sichtbefunde aus echten Screenshots: Sound-Test und Projektwechsel
  nutzen jetzt dieselbe Client→Außen-Rechnung; der Projekt-Hinweis ist außerdem
  zwei Zeilen hoch. Die 13 Register im F9-Dialog haben 54 statt 46 Einheiten
  Höhe, damit die zweite Zeile nicht mehr über die erste läuft. Die
  Tileset-Inhaltsfläche ist 478 statt 450 hoch, damit die untere Knopfreihe
  nicht unter der horizontalen Scrollleiste verschwindet. Im Inspektor heißt
  der Event-Typ jetzt „Evt" statt des abgeschnittenen „Event", der F5-Button
  „Objekte (F5)" statt „NPCs/Objekte (F5)", und die F6-Seitenvorschau nutzt
  das kurze „[immer/+]" statt „[immer/weitere Bedingungen]". Im F11-Editor
  sind Schlüsselwörter/Konstanten fett und Kommentare kursiv; Strg+Leertaste
  vervollständigt Ruby-/RGSS-Begriffe über `script_complete`
  (portabel in `script_syntax.h`, geprüft in `json_test.cpp`).
- Betroffene Stellen: `src/editor/dialog_layout.h`, `dialog_win.h`,
  `help_dialog_win.h`, `undo_history_win.h`, `colors_dialog_win.h`,
  `first_run_dialog_win.h`, `first_run_layout.h`, `playtest_dialog_win.h`,
  `tooltip_win.h`, `help_layout.h`, `editor_main.cpp`, `build.ps1`.
- Tests: `tools/dialog_layout_test.cpp` (22 Prüfungen: Maße, Außenmaß,
  Erststart-Reihen, Quellverträge) ist in `build.ps1` eingetragen; der letzte
  Lauf war 22/22 grün. Die angepassten `first_run_test`, `playtest_options_test`,
  `help_context_test`, `undo_history_test` und `editor_colors_test` bleiben
  grün.
- Gegenprobe: mit dem bereits kompilierten Test (ohne neuen Build) wurden
  nacheinander `tooltip_update_dpi` im Erststart, `dialog_client_to_outer` im
  Playtest-Dialog und `FIRST_RUN_BUTTON_HEIGHT` im Erststart entfernt; jedes
  Mal wurde genau der zugehörige Quellvertrag rot, danach zurückgebaut.
- Offen: Windows-Sichtprüfung 100/125/150/200 % und Monitorwechsel; kein
  Commit/CI in diesem ZIP. `docs/preview_dialogs_3_2.svg` ist eine
  schematische Vorschau (Bildgenerierung scheiterte an fehlendem Guthaben).
  Der abschließende Build lief dagegen grün; echte Screenshots aller Fenster
  liegen unter `docs/screens/` und haben die oben genannten Sichtfehler
  aufgedeckt und bestätigt.

### [Editor] 3D-Kartenbau: XP-Draufsicht und direkte Auswahl — umgesetzt, Abnahme offen
- Symptom/Wunsch: Der Editor hatte zwar freie Kamera, Ziehen, Raster, Strg-Z
  und Duplizieren, aber keine XP-typische Kartenansicht von oben. Der
  vorhandene Extracode bot Strg+D nicht, das Duplikat sprang fest einen Meter
  weit, und ein Objekt mit Y-Versatz konnte nicht einfach auf das Gelände
  gesetzt werden.
- Umsetzung: `editor_camera.h` rechnet Perspektive und echte Orthografie
  portabel. Renderer, Terrain-Picking, Objekt-Picking, Marker-Picking, Hover,
  Pinselstrich, Kontextmenü und beide Drag-Wege nutzen denselben
  `EditorViewRay` mit pixelgenauem Ursprung. Die Draufsicht hat eine eigene,
  nicht degenerierte Kamerabasis (Welt-Z als „oben"), W/A/S/D und rechte
  Maustaste schieben die Karte, Rad/Q/E ändert die sichtbare Spannweite.
  `Strg+0` schaltet um und stellt die perspektivische Kamera wieder her, `F`
  zentriert Objekt, Event oder NPC. `Strg+D` geht über den vorhandenen
  Undo-/Auswahlpfad und versetzt die Kopie um das aktuelle Raster. Im
  Kontextmenü gibt es „Auf Gelände absetzen": `object_drop_to_terrain_prepare`
  entfernt nur den optionalen Y-Versatz, weil die Geländehöhe bereits
  automatisch folgt. Nachzug: Pfeiltasten verschieben jetzt auch den
  ausgewählten Event-/NPC-Marker um eine Rasterzelle
  (`map_marker_nudge_target`, ein Undo-Schritt); `Umschalt+R` dreht in
  5-Grad-Schritten statt 15/30 Grad. Das vierte XP-Zeichenwerkzeug
  **Füllen** ist ebenfalls ergänzt: ein Klick erzeugt über
  `splat_edit(0, 0, Kartenbreite, Kartenhöhe, ...)` genau eine Bodenfläche
  statt einer Stempelflut — derselbe Terrain-Budgetpfad, ein Undo-Schritt.
  Werkzeugleiste, Zeichnen-Menü, Einstellungen (Form 3), Hilfe und portable
  Formtests sind nachgezogen. Zusätzlich schaltet `G` das Raster jetzt wirklich
  aus (`grid_off`, `active_grid() == 0`) statt nur auf 0,01 m: Objekte, Marker,
  Setzen, Pinsel, Höhe und neue Events folgen dann frei dem Cursor; das lokale
  Raster in der Ansicht verschwindet. `object_drag_prepare` behandelt 0 als
  gültigen Frei-Modus, negative Werte bleiben ungültig. Das vierte
   XP-Werkzeug **Auswahl** zieht jetzt ein geländefolgendes Rechteck auf;
   portable `map_area_select` findet Objekte und Event/NPC-Marker im Bereich,
   `Entf` löscht alle (ein Undo-Schritt) und `Strg+D` dupliziert die Objekte
   um eine Rasterzelle (ebenfalls ein Undo-Schritt). `Strg+X`/`Strg+C`/`Strg+V`
   übertragen Objekte und Events des Bereichs an eine neue Kartenstelle;
   `map_area_clipboard.h` arbeitet transaktional auf einer Kartenkopie. Objekte
   UND Events bilden die gemeinsame Ankernmitte, wodurch ihre relative Anordnung
   erhalten bleibt und auch reine Event-Auswahlen funktionieren. IDs und Namen
   werden nacheinander eindeutig vergeben. Fehler erzeugen weder Kartenänderung
   noch leeren Undo-Schritt; das Bearbeiten-Menü kennt Bereichsauswahl und
   Bereichsablage. NPCs bleiben bewusst außen vor (keine stabile ID);
   Ausschneiden wird bei enthaltenen NPCs abgelehnt, statt sie ohne Kopie zu
   löschen.
- Betroffene Stellen: `src/editor/editor_camera.h` und
  `map_area_clipboard.h` (neu), `object_props_form.h`, `map_interaction.h`,
  `editor_main.cpp`, `shortcut_catalog.h`, `help_text.h`, `tools/json_test.cpp`.
- Tests: portable ortho-/Perspektivstrahlen, Zoomgrenzen, Duplikat- und
  Absetzverträge sowie ein Quellvertrag für Rendering/Picking/Menüs sind
  ergänzt. `build.ps1` hat beide EXEs erfolgreich erzeugt. **Offen:** Testlauf,
  Sabotage-Gegenproben und Windows-Sichtprüfung der Draufsicht.

### [Editor] Neue Events immer leer — Vorlagen ergänzt, Abnahme offen
- Symptom/Wunsch: XP-typische Bausteine wie Truhe oder Tür mussten jedes Mal
  aus leeren Seiten, Item-Befehl, Self-Switch und Bedingung zusammengesetzt
  werden.
- Umsetzung: `event_templates.h` erzeugt portabel leeres Event, Text-NPC,
  Truhe, Tür und Schalter. Truhe/Tür/Schalter nutzen das XP-Muster Aktion →
  Self-Switch A → bedingte zweite Seite; die Truhe gibt einen Heiltrank und
  zeigt danach „Die Truhe ist leer.“. Das Kontextmenü auf freiem Boden in der
  Ereignisebene bietet alle vier Vorlagen. `ev_new_event_from_template` ist
  auch der Pfad des bisherigen leeren Events: Rasterposition, freie ID und
  Name, F6-Auswahl und ein benannter Undo-Schritt bleiben gemeinsam.
- Tests: `tools/json_test.cpp` prüft Befehle, Seiten/Self-Switch-Bedingung,
  eindeutige IDs/Namen, Serialisierung und unveränderte Karte bei Fehlern;
  Quellverträge sichern Menü und gemeinsamen Erzeugungspfad. Der Editor-Build
  ist erfolgreich. **Offen:** Testlauf und Windows-Sichtprüfung.

### [Editor] F1 half überall gleich, Felder waren unkommentiert — erledigt (B9, Teil 3)
- Symptom: F1 öffnete immer denselben langen Text. Wer in der Datenbank stand,
  musste darin erst die Datenbank suchen. Und Felder wie „Anzahl ändern",
  „Terrain-Tag" oder „Startscript" hatten keinen Hinweis — nur die
  Werkzeugleiste brachte Texte mit.
- Fix:
  * `help_context.h`: 25 Abschnitte, einer je Fensterklasse (Hauptfenster,
    F2, Neue Karte, F6, F9, F11, F7, F3, F5, Projekt, F8, Playtest-Status,
    Playtest-Optionen, Probleme, Log, Befehlsauswahl, Befehls-Einstellungen,
    Asset-/Grafik-Browser, Script-Suche, Script-Fehler, Hilfe, Verlauf, Farben,
    Erste Schritte). Das Hilfe-Fenster hat jetzt drei Reiter; F1 fragt
    `GetForegroundWindow`, ordnet über den Klassennamen zu und springt auf den
    Abschnitt. Hauptfenster und unbekannte Fenster bleiben beim Überblick.
    Hilfe → „Dialoge..." öffnet die Liste von Hand.
  * **Modale Dialoge fragen F1 selbst ab.** Platzieren (F5), Playtest-Optionen,
    Grafik- und Asset-Browser sowie die gemeinsame `modal_loop` (F2, Neue Karte)
    haben eine eigene Nachrichtenschleife — die F-Tasten-Abfrage der
    Hauptschleife läuft dort nicht. `help_context_handle_f1` wird in jeder
    dieser Schleifen vor `IsDialogMessageW` gefragt; Umschalt+F1 bleibt auch
    dort die Kürzel-Übersicht.
  * `tooltip_catalog.h` + `tooltip_win.h`: 177 kurze Erklärungen in 24
    Fenstern. Ein Tooltip-Control je Fenster, `TTF_SUBCLASS` — die
    Nachrichtenschleifen müssen nichts nachreichen. Angehängt werden sie über
    `EnumChildWindows`, also auch in den Scroll-Panels; unbekannte Kennungen
    bleiben ohne Text statt mit Ratespiel.
  * **Die Fensterklasse ist Teil des Schlüssels.** Beim Ausbauen fiel auf, dass
    Control-Kennungen nur je Fenster eindeutig sind: 8401 ist im Platzier-Dialog
    die Art und im Asset-Browser der Ordner, 8420 die Übernehmen-Taste bzw. die
    Bilderliste, 8500 ein Befehlsfeld bzw. der dritte Erststart-Knopf. Ohne die
    Klasse hätte ein Fenster den Text des anderen gezeigt.
- Betroffene Stellen: `src/editor/help_context.h`, `src/editor/tooltip_catalog.h`,
  `src/editor/tooltip_win.h`, `src/editor/help_dialog_win.h`,
  `src/editor/help_layout.h`, `src/editor/help_text.h`,
  `src/editor/shortcut_catalog.h`, `src/editor/editor_main.cpp`,
  `src/editor/script_dialog_win.h`, `src/editor/playtest_dialog_win.h`,
  `src/editor/undo_history_win.h`, `src/editor/colors_dialog_win.h`,
  `src/editor/first_run_dialog_win.h`, `src/editor/placement_dialog.h`,
  `src/editor/graphic_browser_win.h`, `src/editor/event_asset_browser_win.h`,
  `src/editor/event_command_dialog_win.h`,
  `src/editor/event_command_settings_win.h`, `src/editor/script_search_win.h`,
  `src/editor/script_backtrace_win.h`.
- Tests: `tools/help_context_test.cpp` (22) und `tools/tooltip_test.cpp` (19).
  Beide prüfen nicht nur den Katalog, sondern als **Vertrag gegen die Quellen**:
  jede registrierte Fensterklasse braucht einen Abschnitt (Ausnahmen:
  Scroll-Panel, Zeilenrand, 3D-Ansicht), jede Tooltip-Kennung muss mit genau
  dem Wert definiert sein, jede Katalog-Klasse muss registriert sein, und
  jedes der 25 Fenster muss `tooltip_attach` aufrufen.
- Gegenprobe: ein entfernter Hilfe-Abschnitt wird als „ohne Hilfe:
  RuneEditorColorsDlg" gemeldet; eine verschobene Kennung als „Katalog 8057,
  Quelle 8056"; ein entfernter `tooltip_attach`-Aufruf als „fehlt: …"; eine
  falsch zugeordnete Fensterklasse als doppelte Kennung innerhalb der Klasse;
  eine entfernte F1-Abfrage in einer modalen Schleife als „fehlt: …".
- Offen: Windows-Pixel-Sichtprüfung der neuen Fenster und Reiter.

### [Editor] B9 Teil 2 brach den Windows-Build — erledigt (B9, Nachtrag)
- Symptom: CI-Lauf zu `d0f33ed` — „Windows-Build (Rune3D + RuneEditor)" scheitert
  im Schritt „Bauen", die anderen drei Stufen sind grün. Alle portablen Tests
  liefen durch, die Win32-Attrappen auch: der Fehler steckt erst in der echten
  Übersetzungseinheit `editor_main.cpp` mit ihren eingebundenen Headern.
- Ursache (zwei Fehler, beide nur im Windows-Build sichtbar):
  * `sc_snapshot`/`sc_push_undo` wurden in `script_dialog_win.h` von
    `sc_paste`/`sc_duplicate`/`sc_move_to` aufgerufen, aber erst 70 Zeilen
    tiefer definiert — C++ verlangt die Deklaration vor dem ersten Aufruf.
  * `first_run_refresh` war in `editor_main.cpp` nicht-statisch
    vorwärtsdeklariert und im Fenster-Header `static` definiert — „was
    declared 'extern' and later 'static'".
- Fix: zwei Vorwärtsdeklarationen direkt bei den übrigen `sc_*`-Deklarationen;
  `first_run_refresh` ist wie `undo_history_refresh` nicht mehr `static`.
- Neuer Wächter: `tools/editor_linkage_test.cpp` (18) liest `editor_main.cpp`
  **so wie der Compiler** — mit allen Repo-Headern in der richtigen Reihenfolge,
  jede Datei einmal — und prüft zwei Regeln: (A) jede freie Funktion ist vor
  dem ersten Aufruf deklariert, (B) keine `static`-Definition nach einer
  nicht-statischen Deklaration. Klassenmitglieder, Lambdas und Aufrufe über
  Objekt/Pfeil/Namensraum bleiben außen vor; der Scanner prüft sich zuerst
  selbst (neun Prüfungen gegen kurze Beispielquellen).
- Gegenprobe: beide Fehler einzeln zurückgebaut — der Wächter meldet sie mit
  Datei und Zeile („erster Aufruf …, Deklaration/Definition erst …" bzw.
  „static-Definition … nach nicht-statischer Deklaration …").
- Stolpersteine beim Bau des Wächters (für künftige Scans dieser Art):
  Include-Zeilen müssen VOR dem Entfernen von Literalen gelesen werden;
  ein nackter Block `{ … }` braucht einen Rahmen, sonst hebt sein `}` eine
  Ebene zu viel auf; `std::string s(n, '\0');` im Funktionsrumpf sieht aus wie
  eine Funktionsdeklaration (most vexing parse) und darf keinen Anker setzen.
- Betroffene Stellen: `src/editor/script_dialog_win.h`,
  `src/editor/first_run_dialog_win.h`, `tools/editor_linkage_test.cpp`,
  `build.ps1`, `.github/workflows/ci.yml`, `README.md`.
- Offen: unverändert — kontextsensitives F1 je Dialog, Tooltips, Undo über
  mehrere Dokumente hinweg, Windows-Pixel-Sichtprüfung der neuen Fenster.

### [Editor] Kein Undo in F9/F11, feste Marker-Farben, kein Einstieg für Neulinge — erledigt (B9, Teil 2)
- Symptom: In der Datenbank und im Script-Editor gab es kein Strg+Z — ein
  versehentlich gelöschter Eintrag war vor dem Speichern nur durch Neuladen
  zu retten (was alle anderen Änderungen mitnahm). Die Marker-Farben der
  3D-Ansicht standen fest im Code. Ein neuer Nutzer stand vor einem leeren
  Editor ohne Hinweis, dass zuerst ein Projekt und eine Karte nötig sind.
- Fix:
  * `document_snapshot.h` (portabel): Schnappschuss aus Hauptdokument plus
    benannten Nebenteilen. Nötig, weil F9 die 999 Schalter-/Variablen-Namen
    in eigenen Registern hält und erst beim Speichern ins JSON schreibt —
    ein Undo nur der Wurzel hätte sie verloren. Die Nebenteile werden nicht
    ins Hauptdokument gemischt (kein erfundenes Feld beim Rückgängig).
  * F9: Schnappschuss vor jeder Änderung, Neu, Löschen, Kopieren, „Anzahl
    ändern"; Strg+Z/Y in der Nachrichtenschleife (WM_KEYDOWN geht ans
    fokussierte Control, nicht an den Dialog). In Eingabefeldern bleibt das
    native Undo des Feldes.
  * F11: Schnappschuss vor Neu/Löschen/Einfügen/Duplizieren/Verschieben;
    Strg+Z/Y wirkt nicht im Codefeld und nicht im Namensfeld.
  * `editor_colors.h` + `colors_dialog_win.h`: 14 Farben, Standard = exakt die
    bisherigen Konstanten. Modusloser Dialog mit Muster, Hex-Feld und
    Windows-Farbwähler; Änderungen sind sofort im Bild. Gespeichert wird nur,
    was geändert ist; fremde Schlüssel in `colors` bleiben erhalten.
  * `first_run.h` + `first_run_dialog_win.h`: vier Schritte mit Häkchen und
    Sprungknöpfen, Stand aus den echten Daten. Öffnet sich nur, solange etwas
    offen ist und nicht abgestellt wurde. Der Playtest-Schritt wird gemerkt.
- Betroffene Stellen: `src/editor/document_snapshot.h`,
  `src/editor/editor_colors.h`, `src/editor/colors_layout.h`,
  `src/editor/colors_dialog_win.h`, `src/editor/first_run.h`,
  `src/editor/first_run_layout.h`, `src/editor/first_run_dialog_win.h`,
  `src/editor/editor_settings.h`, `src/editor/editor_main.cpp`,
  `src/editor/script_dialog_win.h`, `src/editor/shortcut_catalog.h`,
  `src/editor/help_text.h`.
- Tests: `tools/document_snapshot_test.cpp` (19), `tools/editor_colors_test.cpp`
  (25), `tools/first_run_test.cpp` (22). Neue portable Stufe in `build.ps1` und
  `.github/workflows/ci.yml`.
- Der Farbvertrag hat eine übersehene Stelle gefunden: der Umriss beim
  Aufziehen einer Fläche (Rechteck/Ellipse) benutzte die Pinsel-Farben weiter
  fest. Zusätzlich wurde das Cursor-Raster als 14. Farbe aufgenommen.
- Gegenprobe: ein entfernter `sc_push_undo`-Aufruf wird vom Vertrag gemeldet.
- Offen: kontextsensitives F1 je Dialog, Tooltips, Undo über mehrere Dokumente
  hinweg; Windows-Pixel-Sichtprüfung der neuen Fenster.

### [Editor] Undo ohne sichtbaren Verlauf, Kürzel nur teilweise dokumentiert — erledigt (B9, Teil 1)
- Symptom: Strg+Z wirkte, aber niemand sah, WAS der nächste Schritt zurücknimmt —
  die Stapel hielten anonyme Karten-Schnappschüsse. Mehrere Schritte zurück
  hieß blind oft drücken. Die Kürzel standen verstreut: ein Teil im F1-Text,
  ein Teil in Menüzeilen, ein Teil nur im Code; F1 war eine MessageBox ohne
  Scrollen und ohne Suche.
- Fix:
  * `undo_history.h` (portabel): benannte Schritte, Limit 50, Redo-Zweig
    verfällt bei neuer Änderung, gleicher Stand erzeugt keinen Schritt.
    Zeilen (neueste zuerst, danach die wiederholbaren) und ein Plan je Zeile,
    damit „bis hierhin" genau die richtige Anzahl Schritte ausführt.
  * 22 Aufrufstellen benannt („Boden gemalt", „Event angelegt", „Objekt mit
    Pfeiltaste verschoben" …); Statuszeile nennt den Namen.
  * `undo_history_win.h`: modusloses Fenster (Strg+Umschalt+H, Ansicht-Menü),
    Doppelklick springt bis zur Zeile. Bricht ab, wenn offene Eingaben erst
    übernommen werden müssen - das Fenster zeigt dann den echten Stand.
    Kartenwechsel leert auch ein offenes Fenster.
  * `shortcut_catalog.h` (portabel): 45 Kürzel in 7 Gruppen mit Kontext
    (Editor / 3D-Ansicht / F6 / F11 / Mal-Modus). `help_text.h` enthält den
    bisherigen Bedienungstext wortgleich, `help_dialog_win.h` zeigt beides in
    zwei Reitern; Umschalt+F1 öffnet direkt die Kürzel, Suchfeld filtert.
  * Bewusst **Strg+Umschalt+H** für den Verlauf, nicht Strg+Umschalt+Z:
    Letzteres erwarten viele als „Wiederholen".
- Betroffene Stellen: `src/editor/undo_history.h`,
  `src/editor/undo_history_win.h`, `src/editor/shortcut_catalog.h`,
  `src/editor/help_text.h`, `src/editor/help_dialog_win.h`,
  `src/editor/help_layout.h`, `src/editor/editor_main.cpp`.
- Tests: `tools/undo_history_test.cpp` (26), `tools/shortcut_catalog_test.cpp`
  (21, Vertrag gegen `editor_main.cpp`). Neue portable Stufe in `build.ps1`
  und `.github/workflows/ci.yml`.
- Gegenproben: erfundene Menü-Kennung und ein fehlender F7-Eintrag werden
  gemeldet; die Alias-Falle (`current` und `out` dieselbe Variable) wurde erst
  durch den Test sichtbar und ist behoben. Der F-Tasten-Vertrag prüfte anfangs
  nur F12, weil F1..F11 in einer Tabelle stehen - jetzt zählt auch `case VK_Fn:`.
- Offen: Undo in F9 (Datenbank) und F11 (Script-Editor); Windows-Pixel-
  Sichtprüfung der beiden neuen Fenster.

### [Editor] Playtest ohne Optionen (nur aktuelle Karte, immer mit Titel) — erledigt (B8)
- Symptom: F4 startete immer die aktuelle Editor-Karte von deren Startpunkt aus
  und immer über den Titel. Eine bestimmte Stelle testen hieß hinlaufen; einen
  Kampf testen hieß Zufallskämpfe provozieren. Debug-Modus gab es nicht.
- Fix:
  * `playtest_options.h` (portabel): Kartenwahl (aktuell / Projektstart / feste
    Karte), Position X/Z, Blick in Grad, Titel, Debug, Kampf-Test mit Truppe;
    Prüfung (endlich, ±1e6, Position paarweise, Kampf braucht Truppe, Kampf
    schließt Titel aus), Argumentbau, Klartext-Kurzfassung, JSON-Roundtrip.
  * `playtest_dialog_win.h` + `playtest_layout.h`: Dialog auf Umschalt+F4 und
    Datei → „Playtest-Optionen...". Häkchen grauen ihre Felder aus; „Starten"
    übernimmt und startet, „Nur speichern" übernimmt ohne Start. **F4 bleibt
    ein Tastendruck** und startet mit den gespeicherten Werten. Eigene
    Fensterklasse (`...OptionsDlg`), weil `RuneEditorPlaytestDlg` dem
    Statusfenster mit anderer WndProc gehört.
  * `win_project_cli.h`: `--start-x/--start-z/--start-yaw/--title/--debug/
    --battle`, Umsetzung in `RUNE_PLAYTEST_*`. Ohne Optionen bytegleich zum
    alten Aufruf; Zusatzoptionen brauchen `--project`, Position nur paarweise,
    keine Duplikate, Titel+Kampf abgewiesen.
  * `game/engine/playtest.rb` + `game/main.rb`: ENV einmal lesen und löschen
    (F5 im Spiel wiederholt die Optionen nicht), Startkoordinaten überschreiben,
    `$DEBUG` setzen, Kampf über `Game.battle_start` (XP-Szenenwechsel S8 bleibt
    intact). Ein nacktes `game/` ohne ENV startet unverändert.
  * `editor_settings.h`: Feld `playtest`, geschrieben nur wenn geändert —
    alte Einstellungsdateien bleiben unverändert.
  * Statusfenster „Playtest läuft" zeigt die aktiven Optionen; F1 nennt
    Umschalt+F4.
- Betroffene Stellen: `src/editor/playtest_options.h`,
  `src/editor/playtest_layout.h`, `src/editor/playtest_dialog_win.h`,
  `src/editor/playtest_win.h`, `src/editor/editor_settings.h`,
  `src/editor/editor_main.cpp`, `src/core/win_project_cli.h`,
  `game/engine/playtest.rb`, `game/engine/boot.rb`, `game/engine/backend.rb`,
  `game/main.rb`.
- Tests: `tools/playtest_options_test.cpp` (43), `tools/playtest_test.rb`,
  `tools/windows_path_test.cpp` (+10 CLI-Verträge). Neue portable Stufe in
  `build.ps1` und `.github/workflows/ci.yml`. `backend_test.rb` verlangt die
  Klassifikation des neuen Moduls (`:backend`) samt `require` in `boot.rb`.
- Offen: Windows-Pixel-Sichtprüfung des Dialogs und ein echter Kampf-Testlauf
  (kopflos ist die Rechnung geprüft, nicht die Pixel).

### [Editor] Tileset ohne Grafikvorschau, Asset-Browser ohne Bild, harte Boden-Kanten — erledigt (B7)
- Symptom: F7 zeigte nur eine Texturliste und eine quadratische Einzelvorschau —
  kein XP-Kachelraster, keine Terrain-Tags. Der Asset-Browser
  (`event_asset_browser_win.h`) war eine reine Textliste ohne Bildvorschau und
  ohne Drag&Drop. Boden-Flächen hatten harte Ränder: `generate_splat` wählte pro
  Quad genau eine Atlas-Zelle über die Quad-Mitte.
- Fix:
  * `tileset_grid.h` (portabel): 8-Spalten-Raster, Bildprüfung, Kachelausschnitte,
    Klick-Treffer, Tilemap-ID ab 384, Autotile-Plätze/Frames und
    Nachbarschaftsmaske, Terrain-Tags 0..7, Vorschau-Skalierung. F7 hat eine
    vierte Spalte mit Raster, Gitterlinien, Auswahlrahmen, Terrain-Ziffer,
    Kachelgröße 32/48/64 px, Tag-Editor und „Tileset speichern"
    (`system.json` → `tileset`, über denselben DocumentStore-Weg wie der
    Kartenbaum).
  * `asset_catalog.h` (portabel) + `graphic_browser_win.h`: 11 Bildsammlungen
    mit Ordnerstruktur, Bildvorschau (WIC, Transparenz-Schachbrett, Pixelmaße)
    und Drag&Drop-Import. Vorhandenes wird nie überschrieben (`asset_free_name`).
    Der bisherige `ec_browse_asset` bleibt für Audio zuständig;
    `ec_browse_asset_rich` verzweigt über `ec_asset_is_audio`.
  * `terrain_blend.h` (portabel) + `MeshVertex.uv2/blend` + Shader-`lerp`:
    weiche Übergänge per smoothstep über die Splat-Kante, ohne zusätzliche
    Quads oder Textur. Breite 0 ist bytegleich zum alten Aufbau.
  * Einheitliche Verweise: `terrain.blend` läuft durch Karte → F9-Vorlage →
    Vorgabe (`Tilesets.uebergang`), F9-Register Tilesets hat `blend` und
    optional `image`, F7 das Feld „Übergang (m)". Ruby:
    `Rune::Gfx.terrain_blend=` / `Rune::Gfx.terrain_blend` — eigener Setter,
    damit `terrain_splats` seine 2-stellige Signatur behält und eigene
    Aufrufe weiter gelten.
- Betroffene Stellen: `src/editor/tileset_grid.h`, `src/editor/asset_catalog.h`,
  `src/editor/graphic_browser_win.h`, `src/world/terrain_blend.h`,
  `src/editor/tile_form.h`, `src/editor/terrain_preview.h`,
  `src/editor/tileset_layout.h`, `src/editor/database_catalog.h`,
  `src/editor/editor_main.cpp`, `src/gfx/mesh_vertex.h`, `src/gfx/renderer.cpp`,
  `src/world/terrain.cpp`, `src/app.h`, `src/ruby/vm.cpp`,
  `game/engine/tilesets.rb`, `game/main.rb`.
- Tests: `tools/tileset_test.cpp` (50), `tools/terrain_test.cpp` (70),
  `tools/tilesets_test.rb`, `tools/json_test.cpp` (1702). Neue portable Stufe
  in `build.ps1` und `.github/workflows/ci.yml`.
- Offen: Windows-Pixel-Sichtprüfung von Raster, Vorschau und Drag&Drop (kopflos
  ist die Rechnung geprüft, nicht die Pixel).
- Nachtrag (Buildfehler, behoben): Der erste Windows-Lauf scheiterte, weil
  `graphic_browser_win.h` INNERHALB von `namespace rune::editor` eingebunden
  wird und sein `#include "editor/asset_catalog.h"` dort zum ersten Mal zog —
  der Header öffnet selbst einen Namespace, also entstand
  `rune::editor::rune::editor::AssetEntry` und alle Namen waren unsichtbar.
  Fix: `asset_catalog.h` auf Dateiebene vorziehen (`#pragma once` macht den
  zweiten Include zum No-Op). Damit das nicht erst nach einem 5-Minuten-
  Windows-Lauf auffällt, prüft `tools/lint_repo.rb` jetzt portabel, ob ein
  Header, der einen eigenen Namespace öffnet, zum ersten Mal innerhalb eines
  Namespace-Blocks eingebunden wird (mittelbare Includes eingeschlossen,
  bereits auf Dateiebene eingebundene Header zählen als abgedeckt).
  Regel für neue Win32-Header: portable Header mit eigenem Namespace immer
  oben in `editor_main.cpp` einbinden, nie nur im Win32-Header.

### [Editor] F9 konnte die XP-Lernliste einer Klasse nicht pflegen — erledigt (B5/B9)
- Symptom: `classes[].learnings` wirkte zwar in der Engine (`Party.lernen_bei_stufe`,
  A9-Nachzug), aber F9 hatte kein Feld dafür — die Lernliste war nur extern editierbar.
- Fix: eigener Feldtyp `DatabaseFieldKind::Learnings` (`database_form.h`) mit
  verlustfreier Anzeige „Stufe:Fertigkeit" (komma-getrennt) und Parse zu
  `[{level, skill_id}]`; `skill_id` als ID oder Name. Alte numerische `skill_id`
  werden als Zahl angezeigt, nicht darstellbare Altdaten gesperrt statt ersetzt.
  Feld ist optional (alte Klassen ohne Lernliste bleiben unverändert). In der
  Klassen-Feldtabelle (`database_catalog.h`) eingehängt; `sync_test.rb` erkennt den
  Feldtyp und die Optional-Markierung.
- Tests: `tools/json_test.cpp` (9 neue Checks: Parse, Round-Trip, Altdaten, Commit;
  1660/0), `tools/level_up_test.rb` (Engine unverändert grün).
- Betroffene Stellen: `src/editor/database_form.h`, `src/editor/database_catalog.h`,
  `tools/json_test.cpp`, `tools/sync_test.rb`.

### [Editor] Karten konnten nicht per Drag&Drop umgehängt werden — erledigt (B3, Teil)
- Symptom: Der Kartenbaum konnte nur ein-/ausrücken (Tab); ein Knoten ließ sich
  nicht unter eine beliebige andere Karte ziehen (XP-Umhängen).
- Fix: portabler Kern `map_tree_move`/`map_tree_reorder`/`map_tree_block_size`
  (`map_tree.h`) verschiebt den Teilbaum (Knoten + Block tieferer Stufen) an eine
  neue Position/Tiefe und normalisiert; kopflos geprüft
  (`tools/editor_workflow_test.cpp`). Win32: `maptree_drag_drop` (modale
  Zieh-Schleife ab `TVN_BEGINDRAG`, Drop-Target-Highlight, Esc/Fangverlust bricht
  ab) hängt als Kind der Zielkarte ein.
- **Folgefix (Deckungsgleichheit + Persistenz):** Der erste Wurf ordnete nur die
  Tiefen um, nicht Dateiliste/Namen — Namen liefen von den Tiefen weg und wurden
  falschen IDs gespeichert; zudem hielt `map_tree` nur Tiefen, die Ordnung ging
  beim Neustart verloren. Jetzt ordnet `maptree_move` Dateiliste, Namen und
  Tiefen mit DEMSELBEN Block (`map_tree_reorder`), löst `cur_map` über den
  Dateinamen neu auf und speichert die Reihenfolge als `map_order` in
  `system.json`; `scan_maps` wendet sie über `map_tree_order_permutation` wieder
  an. Kopflos geprüft (Blockgröße, generisches Umordnen, Deckungsgleichheit,
  Permutation; Stub-Tests für Drop-Zielrechnung und Lockstep+cur_map-Remap).
- **Startkarte festlegen:** Rechtsklick → `maptree_set_start` übernimmt die
  Startposition der Karte (`map["start"]`, sonst Kartenmitte) und schreibt
  `system.json` über `project_start_prepare`; Startkarte fett, Menü-Häkchen,
  3D-Marker aufgefrischt. (Statuszeile nutzt `.c_str()` — `status_mode` nimmt
  `const wchar_t*`, kein `std::wstring`.)
- **Neue Karte als Unterkarte:** Rechtsklick → `open_map_new(parent_file)` merkt
  die Elternkarte vor; nach dem Anlegen hängt `apply_new_from_dlg` die neue Karte
  mit derselben Zielrechnung wie Drag&Drop hinter die Elternkarte (Tiefe =
  Eltern+1, `maptree_move` speichert Tiefen + Reihenfolge). Stub-geprüft.
- **Kopieren/Einfügen:** „Karte kopieren" legt die Quelldatei in `g.map_clipboard`;
  `maptree_paste` liest die Quelle (nach `prepare_map_departure`), erzeugt eine
  frische `weltNN`-ID, setzt Name + „ (Kopie)", schreibt eine neue Karte (darf
  keine bestehende ersetzen) und hängt sie als Geschwister gleicher Tiefe hinter
  den Quellen-Teilbaum (`maptree_move`). Mehrfaches Einfügen möglich. Stub-geprüft
  (Geschwister von Wurzel/Blatt, großer Teilbaum) + Compile-Stub mit echten
  Signaturen.
- Nachtrag (B3-Rest, erledigt): Mehrfachauswahl, Karten-Gruppen (Ordner) und
  Icon je Karte. Zwei Sichten auf dasselbe Dokument: `rows`/`depth` sind der
  Baum MIT Ordnern, `files`/`names` bleiben die reine Kartenliste in
  Baumreihenfolge (`map_tree_document.h`). Auswahl-Wurzelrechnung, Verschieben
  und Löschen stehen portabel in `map_tree_rows.h` und sind kopflos geprüft
  (`tools/editor_workflow_test.cpp`, 160 Prüfungen). Gespeichert wird in
  `system.json`: `map_groups`, `map_order` (mit `gruppe:`-Schlüsseln),
  `map_tree` (Tiefen) und `map_icons`. Die Engine liest keines dieser Felder —
  sie sind reine Editor-Sicht, Spiellogik bleibt unberührt.
- Betroffene Stellen: `src/editor/map_tree.h`, `src/editor/map_tree_document.h`,
  `src/editor/map_tree_rows.h`, `src/editor/map_tree_icons.h`,
  `src/editor/editor_main.cpp`, `tools/editor_workflow_test.cpp`.

### [Engine] XP-Lernliste der Klasse wirkte nicht beim Stufenaufstieg — erledigt (A9-Nachzug)
- Symptom: `classes[].learnings` war im Datenmodell vorhanden (RPG::Class,
  Loader), aber `Party.level_up!`/`setup` lernte darüber keine Fertigkeiten —
  ein Held bekam seine Klassen-Fertigkeiten nie automatisch.
- Fix: `Party.lernen_bei_stufe(actor, stufe, bis:)` lernt beim Setup alle
  Lernungen bis zur Startstufe und beim Aufstieg (beide Pfade: prozentual und
  Parameterkurve) genau die der neuen Stufe; `skill_id` darf ID oder Name sein
  (Auflösung über `skill_def`). Abwärtskompatibel: ohne Klasse/Lernliste nichts.
- Offen (Folgeschritt): ein F9-Feld, das die Lernliste pflegt.
- Betroffene Stellen: `game/engine/party.rb`, `tools/level_up_test.rb`.

### [Editor/Engine] F10-Problemliste ohne Severity-Filter — erledigt (B8, Teil)
- Symptom: Der Probleme-Dialog (F10) listete alle Meldungen ungefiltert; keine
  Unterscheidung Fehler/Warnung, keine Ort-Information für einen Sprung zum
  Auslöser.
- Fix: Combo „Alle Probleme / Nur Fehler / Nur Warnungen" im Probleme-Dialog
  (`pb_matches`/`pb_refresh`, `IDPB_FILTER`); die Auswahl bleibt über einen
  Neu-Scan erhalten, die Kopfzeile zeigt „X von Y Problem(e)". Backend in
  `Issues`: `filter(severity:, area:)`, `counts` und optionale `location`
  (`map`/`event`/`path`/`object`/`command`) je Meldung, abwärtskompatibel.
- Nachzug: **Doppelklick springt zum Auslöser.** Der Scan verortet jeden Fund
  (`IssueLocation`: Event-/Objekt-Index, Seite, Oberbefehl); `pb_jump_to` wählt
  Objekt-Funde in der Objektliste und öffnet Event-Funde in F6 mit Seite und
  Oberbefehl (offene Eingaben werden vorher aufgelöst). `g_pb.shown` bildet die
  gefilterten Zeilen auf `g_issues` ab.
- Offen (Folgeschritt): „alle beheben"-Hinweise, MapCheck-Regeln sichtbar.
- Betroffene Stellen: `src/editor/editor_main.cpp` (Probleme-Dialog/Scan),
  `game/engine/issues.rb`, `tools/issues_test.rb`.

### [Editor] Keine Log-Ansicht im Editor — erledigt (B8)
- Symptom: `core::log_info/warn/error` schrieben nur nach stdout, OutputDebugString
  und die Logdatei. Im Editor gab es keinen Weg, die letzten Meldungen zu sehen,
  ohne die Datei extern zu öffnen; Warnungen/Fehler beim Laden, Import oder
  Playtest blieben unsichtbar.
- Fix: begrenzter, thread-sicherer Ringpuffer `core/log_buffer.h` (500 Zeilen,
  älteste fallen heraus); `core/log.cpp` speist ihn bei jeder Zeile und bietet
  `log_recent(min_level)`/`log_buffer_size()`/`log_clear_buffer()`. Modusloser
  Dialog „Log" (Ansicht-Menü „Log anzeigen...", `open_log_dialog`/`log_proc`)
  mit Schwere-Filter (Combo „Alle Zeilen / Warnungen + Fehler / Nur Fehler"),
  „Aktualisieren" und sichtbarer neuester Zeile; Kopfzeile „X von Y Logzeile(n)".
- Tests: `tools/log_buffer_test.cpp` (Kapazitätsgrenze, Filter, Reihenfolge,
  Schwere-Klemmen 0..2, clear, Kapazität 0 -> 1) — in CI und build.ps1 registriert.
- Betroffene Stellen: `src/core/log_buffer.h`, `src/core/log.cpp`/`.h`,
  `src/editor/editor_main.cpp` (Log-Dialog, Ansicht-Menü, F1-Hilfe).

### [Engine] Animationen ohne Textur-Partikel (`animations.sheet`) — erledigt (C13)
- Symptom: Eine im F9-Register „Animationen" gepflegte Animation erschien nur
  als farbiger Box-Partikeleffekt; das Bild-Feld `sheet` (XP `animation_name`)
  wurde gelesen, aber nicht gezeichnet.
- Fix: reine Ruby-Leitung, das Backend kann längst Texturboxen (`Gfx.box` mit
  Texturname als 11. Argument, Kachel 0 = rohe UV, ganze Textur pro Fläche).
  `Animations.sheet` löst `sheet`/`animation_name` (trimmt, leer -> nil);
  `Animations.werte` trägt `sheet` und wählt Weiss als Farbe, wenn eine Textur
  ohne eigens gepflegte Farbe vorliegt (eine gepflegte Farbe tönt weiter).
  `Animations.spiele` reicht `texture:` an `Effects.burst`; das merkt die
  Textur pro Partikel und `Effects.draw` gibt sie als 11. box-Argument weiter.
  Ohne geladene Textur zeichnet `Gfx.box` automatisch farbig weiter (graceful).
  Kampf (`Battle`) und Karte (`MapEffects`) erben die Textur ohne eigene Änderung.
- Tests: `tools/animations_test.rb` (sheet-Lesart, Weiss-Standard, Tönung,
  Weitergabe an Effects) und `tools/effects_test.rb` (Textur pro Partikel,
  11. box-Argument, leer/Whitespace -> nil, Trimmen) — beide grün.
- Betroffene Stellen: `game/engine/animations.rb`, `game/engine/effects.rb`.

### [Editor] MapCheck-Regeln nicht sichtbar, keine Beheben-Hinweise — erledigt (B8)
- Symptom: Der Probleme-Dialog (F10) zeigte Funde, aber nicht, welche Regeln
  der Scan überhaupt prüft und wie man sie behebt. Wer eine Meldung einordnen
  oder korrigieren wollte, musste den Quelltext von `issues_scan_map` bzw.
  `mapcheck.rb` lesen.
- Fix: portabler Katalog `src/editor/issue_rules.h` — 23 Regeln in 8 Bereichen
  (Objekte, Block-Zonen, Erreichbarkeit, Zufallskämpfe, Gelände, Atmosphäre,
  Events, Befehle, je mit typischer Schwere 1/2) plus `issue_area_hints()`:
  je Bereich ein knapper „alle beheben"-Hinweis (welcher Dialog/welches Feld).
  `issue_rules_text()` zeigt erst die Regeln, dann die Hinweise. Der Katalog
  beschreibt die Prüfungen und den Korrekturweg, implementiert/behebt sie nicht
  (die Prüfung bleibt beim Scan, Spiegel von `game/engine/mapcheck.rb`). Neuer
  Knopf „Regeln & Hinweise" im F10-Dialog (`IDPB_REGELN`) zeigt den Text.
- Tests: `tools/issue_rules_test.cpp` (Wohlformung, Bereichsabdeckung,
  zusammenhängende Gruppierung, Textmarker Fehler/Warnung, F10-Verweis,
  Hinweis-Abdeckung je Bereich) — in CI und build.ps1 -Test registriert.
- Betroffene Stellen: `src/editor/issue_rules.h`, `src/editor/editor_main.cpp`
  (Probleme-Dialog: Knopf + Handler).

### [Editor] RGSS-Backtrace nur erste Zeile, kein Auswahlfenster — erledigt (B8)
- Symptom: Strg+G in F11 sprang nur zur ERSTEN brauchbaren Angabe einer
  eingefügten Fehlermeldung (`script_error_parse`). Der Aufrufstack (weitere
  Frames) war nicht sichtbar; man konnte nicht gezielt zu einer anderen
  Frame-Zeile springen.
- Fix: portabler Mehrframe-Parser `script_error_parse_backtrace` (in
  `script_error.h`) liefert alle brauchbaren Zeilen in Reihenfolge, je mit
  Methodenname (`script_error_method` liest `in 'update'` / ``in `update'``).
  `sc_goto_error` springt bei einer einzelnen Angabe direkt wie bisher und
  öffnet bei mehreren Frames das moduslose Fenster „Backtrace – Fehlerzeile
  wählen" (`script_backtrace_win.h`, IDs 6151–6154). Doppelklick/„Springen"
  löst die Angabe auf (`script_error_resolve`), zeigt das Script
  (`sc_show_script`) und markiert die Zeile (`sc_mark_error_line`).
- Tests: `tools/json_test.cpp` (Methodenname inkl. Backtick/Leerzeichen/leer/
  ohne Schlussquote, Mehrframe-Reihenfolge, Kopfzeile ohne Methode, Section-
  Frames, Überspringen nicht brauchbarer Zeilen, Zeile 0, Einzelframe) — 1676/0.
  Win32-Hülle zusätzlich mit Compile-Stub geprüft.
- Betroffene Stellen: `src/editor/script_error.h`, `src/editor/script_dialog_win.h`
  (sc_goto_error), `src/editor/script_backtrace_win.h`, `src/editor/editor_main.cpp`.

### [Engine] 3D in Ruby nur immediate-mode, flacher Szenengraph — erledigt (B3D)
- Symptom: Ruby konnte 3D nur über unmittelbare `Rune::Gfx.box/model`-Aufrufe
  pro Frame nutzen. Der `Node`-Szenengraph zeichnete Kinder an ABSOLUTEN
  Positionen (keine Eltern-Transformation), kannte nur Boxen, und es gab keine
  wiederverwendbare 3D-Mathematik (jedes Script rechnete selbst, z. B. Pick).
- Fix: `game/engine/vec3.rb` (`Vec3`) bündelt Vektor-/Rotationsrechnung exakt in
  der Engine-Konvention (Zeilenvektoren, `Rx*Ry*Rz`), inkl. 3x3-Matrizen,
  Euler-Zerlegung (Gimbal-Lock) und hierarchischer Komposition. `Node` erbt jetzt
  Versatz/Drehung/Skalierung vom Elternknoten (`world_transform`, `add` setzt
  `parent`); eine identische Wurzel lässt bestehende flache Karten-Szenen
  unverändert. `Node.new(mesh: id)` zeichnet OBJ-Meshes statt Boxen.
  `Pick.scene`/`Scene#pick` treffen den nächsten sichtbaren Node über Welt-
  Transformationen (mit `Rune::Camera.ray` für Maus-Picking in 3D).
- Tests: `tools/vec3_test.rb` (21 Checks) und `tools/node3d_test.rb` (19 Checks)
  — beide grün, über test_all.rb (CI) und ruby_wasm --all (72 OK/7 bekannte
  WASI-Grenzen). `vec3` in Backend::ROLLEN + boot.rb require (backend_test grün).
- Betroffene Stellen: `game/engine/vec3.rb`, `node.rb`, `scene.rb`, `pick.rb`,
  `backend.rb`, `boot.rb`.

### [Engine] 3D-API war aus dem Script-Editor nicht erreichbar — erledigt (B3D)
- Symptom: Die B3D-API stand nur Engine-intern. Projekt-Skripte im Script-Editor
  (F11, Namensraum `XP`) kamen nicht an die laufende Szene heran (`Game.@scene`
  war privat), konnten Nodes nicht wieder abhängen, und der Maus-Hover
  (`Game.pickables` → `Pick.closest`) traf verschachtelte Nodes nur lokal.
- Fix: öffentlicher Zugriff `Game.scene` (nil-sicher, nil auf dem Titel);
  `Node#remove` hängt einen Knoten samt Teilbaum aus dem Elter aus;
  `Pick.closest` nutzt `world_transform`, sobald ein Kandidat ihn anbietet
  (Nodes in Weltmaß, Events unverändert lokal). Damit erreichen Skripte die
  laufende Welt: `Game.scene.add(Node.new(...))`, Zeichnen/Update übernimmt der
  bestehende Loop. Beispiel in `docs/architecture.md` („3D aus dem Script-Editor").
- Tests: `tools/node3d_test.rb` (+`Node#remove`, `Pick.closest` Weltmaß) und
  `tools/menu_test.rb` (echtes `main.rb`: `Game.scene` aus `XP`-Code erreichbar,
  Node in laufender Szene, Welt-Transformation, `remove`). `menu_test` läuft nur
  unter echtem Ruby (CI), da der WASI-Stack für den Kaltstart zu klein ist.
- Betroffene Stellen: `game/main.rb` (`Game.scene`), `game/engine/node.rb`
  (`remove`), `game/engine/pick.rb` (`closest`).

### [Engine] UI (Menü/Titel/Text) gehört den XP-Defaultscripts, nicht main.rb — vorbereitet (B-XP)
- Symptom: Menü, Titelmenü und Text waren fest in `main.rb` verdrahtet (Esc-Menü,
  `draw_menu`, `enter_title!`). Auch wenn die XP-Defaultscripts geladen sind und
  der Main-Fiber sie treibt, legte die Engine ihr eingebautes Esc-Menü über die
  XP-Szenen — die UI kam nicht aus dem Script-Editor wie in RPG Maker XP.
- Fix (Mechanik): `Game.xp_ui_active?`/`xp_menu_scene?`/`xp_map_scene?`.
  `menu_szene?` erkennt XP-UI-Szenen (hält die Welt an, gibt ihnen den Frame);
  das eingebaute Esc-Menü öffnet nur noch, wenn NICHT `XP::Scene_Map` die Karte
  treibt (die XP-Scene_Map öffnet das Menü selbst via `$game_temp.menu_calling`).
  Der Titel zeichnet eine XP-Titelszene über `Graphics.draw`. Fallback bleibt:
  Engine-Scene_Map/kein Fiber → eingebautes Menü unverändert; stirbt der XP-Fiber,
  übernimmt die Engine-UI wieder (`main_active?` → false).
- Tests: `tools/xp_ui_test.rb` (18 Checks, lädt echtes main.rb ohne Kaltstart).
  WASI --all 73 OK/7 bekannte Grenzen, keine Regression (encounter_test grün).
- Custom-Code-Schutz: Erkennung über Vererbungskette (`is_a?(XP::Scene_Map)` /
  `ancestors`), damit Entwickler-Unterklassen und Reopens von XP-Szenen korrekt
  deferralisieren; eigene Nicht-XP-Szenen fallen auf den Engine-Pfad zurück.
  Ladereihenfolge schützt Overrides (Defaults vor eigenen Projekt-Skripten).
- **S7/S8 umgesetzt — Default-Karte XP-getrieben, Kampf verzahnt:**
  `ensure_main_scene!`/`neue_karten_szene` setzen `XP::Scene_Map`. Klassenwahl
  über `xp_szene_quelle?` (Szenen geladen + 089), nicht über den lebenden Fiber:
  `Game.setup` baut die Karte vor `start_main` — daran war der erste Versuch
  wirkungslos geblieben.
- Karten-Anhalten über den XP-Mechanismus (`break if $scene != self`):
  `Game.battle_start` wechselt eine treibende XP-Karte auf `XP::Scene_Battle`.
  `XPBattleBridge` (`xp_scenes.rb`) gibt dieser Szene nur den Lebenszyklus:
  Kampf aus den XP-Flags starten (falls nicht schon aktiv), in Frames warten,
  `battle_proc` mit XP-Code 0/1/2 aufrufen, zurück auf die Karte. Die Engine
  simuliert/zeichnet den 3D-Kampf genau einmal (A10: kein 2D-Spriteset_Battle).
- Ein Karten-Interpreter: `$game_system.map_interpreter` = `Game.interpreter`,
  damit XP `running?` denselben Stand sieht (kein Kampf mitten im Event).
  `Interpreter#update` ist für den XP-Aufruf ohne dt pro Frame idempotent;
  Aufrufe mit dt drehen unverändert.
- `XPBoot::BlankMap` (präpendiert) setzt die 2D-Felder einer JSON-Karte einmal
  bei der Erzeugung auf XP-Blank-Werte (`RPG::Tileset.new`/`RPG::Map.new`) —
  die Leser bleiben die XP-Originale, `setup`/Custom-Code überschreibt normal.
  Vorher: `Spriteset_Map` rechnete mit nil (`autotile_names[i]`, `display_x/4`,
  `fog_zoom/100.0`). `RPG::Cache` liefert nach `dispose` ein frisches Bitmap.
- Fallbacks: ohne XP-Quelle die Engine-Karte; `xp_szene_fallback!` holt sie
  bei totem Fiber zurück (XP-Szenen haben kein `update(dt)`).
- Custom-Code: `XPBattleBridge.install!` nach den Defaults, vor
  `Scripts.run_startup` — Projekt-Overrides/Unterklassen gewinnen; `BlankMap`
  ruft `super` und überschreibt keine Leser.
- XP-Lese-API für Figuren (`FigureSprite` in Event/Npc) und Helden
  (`XPActor` in Party::Actor), beide per `include` — Engine-Felder und
  Projekt-Erweiterungen gewinnen. Figuren: 2D-Sprite unsichtbar, die Engine
  zeichnet 3D (A10). Helden: eine Quelle (Party-Felder), Kampfwerte über
  `Operands.kampfwert`/`Combat`, Zustände über `Party.state_def`, Ausrüstung
  über die drei Rune3D-Plätze. Ohne diese Namen liefen Spriteset_Map und
  Scene_Menu in NoMethodError — gefunden vom CRuby-Lauf, nicht kopflos.
- Helden-Vertrag als permanenter Test: `xp_boot_test` sammelt alle
  `actor.`/`@actor.`-Namen der 90 Defaults und prüft `respond_to?`.
- Tests: `tools/xp_battle_test.rb` neu (29 Checks, inzwischen 35), `xp_boot_test`
  (Blank-Werte/Setup/Interpreter-Identität/Helden-API+Vertrag/Figuren-API),
  `rgss_graphics_test` (Cache), `encounter_test` (Engine-Fallback + XP-Quelle;
  letztere auf ruby.wasm übersprungen, **CRuby/CI fährt sie grün**: Default-
  Karte XP, kein Skriptfehler, Esc ohne Doppelmenü, Begegnung → Kampfszene,
  ein Interpreter). WASI --all 74 OK/7 bekannte Grenzen.
- Offen: Windows-Sichtprüfung der Renderung (2D-Sprites/Fenster über der
  3D-Welt, Kampfübergang, Rückkehr auf die Karte); XP-Untermenüs
  (Equip/Status) erst am Fenster geprüft.
- Betroffene Stellen: `game/main.rb` (`neue_karten_szene`, `xp_szene_quelle?`,
  `kampf_szene_uebernehmen!`, `xp_szene_fallback!`, `menu_szene?`, Esc-Block,
  Titel-Draw), `game/engine/xp_scenes.rb` (`XPBattleBridge`),
  `game/engine/xp_boot.rb` (`BlankMap`), `game/engine/rgss.rb`
  (`map_interpreter`), `game/engine/interpreter.rb` (Frame-Takt),
  `game/engine/graphics.rb` (`RPG::Cache`), `docs/architecture.md`
  („Default-Karte und Kampf: wer verarbeitet was").

## XP-Defaults im Projekt + Laden/Namenseingabe über XP — ✅ erledigt

- **Ownership-Fehler behoben:** `Scripts.run_startup` evaluierte Einträge mit
  `xp_default` ein zweites Mal in den Namensraum `XP`. `XPBoot` hatte sie
  schon geladen und seine Brücken angehängt — der zweite Durchlauf
  überschrieb `XP::Scene_Battle#main` der `XPBattleBridge` mit dem Original
  (Quelle wechselte von `xp_scenes.rb:152` auf `Section043`) und erzeugte
  doppelte `XP::Game_*`-Klassen. Das betraf jedes neue Projekt, denn der
  Editor legt alle 90 Defaults an. Defaults laufen jetzt nur in `XPBoot`,
  `run_startup` fährt nur Projekt-Scripts (die danach bewusst überschreiben
  dürfen); `XP_BLOCKED` und der tote `:xp`-Zweig sind weg.
- **Import inkrementell:** `XPScriptsImport.merge` ergänzt nur fehlende
  Defaults und lässt vorhandene bytegleich (Custom-Code-Schutz für ein im
  F11-Editor überschriebenes Default). Ein Projekt mit nur `089 - Main`
  bekommt die übrigen 89 — früher brach der Import ab, sobald ein Default da
  war, weshalb er nie wirkte. Nur `000`–`089` zählen als Default, Erkennung
  auch am Namen, kein Doppel-Main, Main bleibt letzter Eintrag.
- **Vorlage + Demo** tragen alle 90 Defaults (92 Einträge); die drei
  bisherigen Einträge sind bytegleich erhalten, `089` bleibt die eigene
  Rune3D-Fassung. Damit zeigt F11 alle 90 und ein gepacktes Spiel (nur
  `game/`) lädt die XP-Szenen aus der JSON — wie XP aus `Scripts.rxdata`.
- **Laden/Namenseingabe auf XP:** Befehl füllt `Game_Temp`
  (`shop_calling`/`shop_goods`, `name_calling`/`name_actor_id`/`name_max_char`),
  `XP::Scene_Map#update` ruft `call_shop`/`call_name`, `XPDialogBridge` bindet
  `Shop`/`NameInput` an `XP::Scene_Shop#main`/`XP::Scene_Name#main` und geht
  zurück zur Karte. `Game_Temp.shop_goods` fehlte bisher ganz. Gewartet wird
  auf das Ruf-Flag **oder** den offenen Dialog (XP hält am Flag an; nur auf
  `Shop.active?` zu warten ließe das Event zu früh weiterlaufen).
  `shop_modal?`/`name_modal?` erkennen jetzt auch die XP-Szenen, damit die
  Engine ihren Dialog nicht danebenzeichnet. Warenübersetzung JSON ↔ XP
  (`[typ, index, preisart, preis]`) über `RGSS.data_id`/`data_key`; `price`
  gesetzt = eigener Preis, sonst Datenbankpreis.
- **Fallback bleibt:** ohne XP-Quelle (`XPDialogBridge.aktiv?` falsch) läuft
  der bisherige Engine-Weg unverändert; leere Warenliste/unbekannter Held
  öffnen kein Fenster, sondern gehen zurück zur Karte.
- Tests: `tools/xp_default_owner_test.rb` neu (11 Checks, echte Kette),
  `tools/xp_dialog_test.rb` neu (27 Checks inkl. echtem `call_shop`/`call_name`),
  `xp_scripts_test` (inkrementell/idempotent/Custom-Code), `xp_battle_test`
  (+6 Modal-Checks), `runtime_boot_test` (gepacktes Spiel lädt Defaults aus
  der JSON; Startkarte ist jetzt `XP::Scene_Map` statt Engine-`Scene_Map`).
  WASI `--all` 76 OK/7 bekannte Grenzen.
- **Test-Anpassungen (CI-Befunde, keine Code-Fehler):** `menu_test` erwartete,
  dass `shop`/`name_input` die Engine-Szene setzen — mit aktiver XP-Quelle
  setzen sie die `Game_Temp`-Flags. Die Checks prüfen jetzt den aktiven Weg
  und zwei zusätzliche Checks den Engine-Fallback mit ausgeschalteter
  XP-Quelle. `runtime_boot_test` erwartete die Engine-`Scene_Map` als
  Startkarte; ein gepacktes Spiel lädt die XP-Szenen aus der JSON, also ist es
  `XP::Scene_Map`. Der neue Paket-Check steht hinter dem Spielstart
  (`Game.setup` kehrt im Titel-Zweig vor `RGSS.setup` zurück).
- **CI: Run 46824691272 success 4/4** (Ruby-Engine 83 OK / 0 Fehler /
  1 übersprungen, Windows-Build 84 OK / 0 Fehler / 0 übersprungen,
  Ruby 3.4.13; C++-Logik und Repo-Hygiene grün).
- Offen: Windows-Sichtprüfung der XP-Dialoge steht weiter aus.

## Laden mit Waffen/Rüstungen + XP-Untermenüs am Fenster — ✅ erledigt

- **Laden (XP 302, alle drei Warentypen):** der Typ gehört zur Identität einer
  Ware (`:item`/`:weapon`/`:armor`) — Item und Waffe dürfen dieselbe ID tragen.
  `kind` im Befehl wählt ihn, `XPDialogBridge.waren_aus_xp` reicht ihn weiter.
  Eine Wahrheit pro Sammlung (`Party.items` bzw. `Party.equipment_stock`),
  Verkaufsliste in XP-Reihenfolge (Items, Waffen, Rüstungen), Verkauf = halber
  Datenbankpreis, vom Ladenpreis gedeckelt. `typ:` ist optional (Default
  `:item`), bestehende Aufrufe bleiben gültig. `Scene_Shop` zeigt die Menge aus
  der Ware statt aus `Party.item_count` (sonst zeigte eine Waffe immer x0).
- **XP-Untermenüs: fünf Lücken an der Index/String-Grenze gefunden und
  behoben.** Geprüft wurde nicht die API (die war vollständig: 55 Actor-Namen,
  29 Party-Namen), sondern was die Fenster zeichnen — dazu wird
  `Bitmap#draw_text` mitgelesen:
  1. `$data_*` nahm nur Integer → `Window_EquipItem` stürzte mit `TypeError`
     ab. `RPG::Adapter::DataArray` nimmt Index **und** String-ID; damit geht
     auch Projekt-Code wie `$data_items['heiltrank']` im F11-Editor.
  2. `RPG::Armor#kind` war der String `"armor"` statt Platz 0..3 (Rune3D
     pflegt `slot`) → keine Rüstung wurde gefunden; `mdef` fehlte ganz.
  3. `weapon_set`/`armor_set` waren leer → Ausrüstungsliste leer. Gefüllt aus
     `classes[].weapons/armors`; **leer heißt hier „alle“**, weil Rune3D eine
     leere Liste nicht einschränkt (`Party.equipment_allowed?`).
  4. `item_number`/`weapon_number`/`armor_number` (und `gain_*`/`lose_*`,
     `use_item`) suchten `"1"` statt `"heiltrank"` → immer 0. Übersetzung
     jetzt in den RGSS-Wrappern, an einer Stelle.
  5. `weapon_id`/`armorN_id` lieferten String-IDs; XP braucht Indizes und vier
     nach `kind` getrennte Plätze. `armorN_id` liefert nur bei passendem
     `kind` eine ID (sonst stünde ein Umhang unter „Schild“). `equip` nimmt
     Index und String-ID.
- `equippable?` war `!item.nil?` und prüft jetzt echt über
  `Party.equipment_allowed?` — dieselbe Klassenquelle wie der Engine-Pfad.
- Tests: `tools/xp_submenu_test.rb` neu (37 Checks, Fensterinhalt wird
  mitgelesen), `shop_test` +18 Checks, `xp_boot_test`-Ausrüstungscheck auf den
  XP-Vertrag gebracht (Index statt String). WASI `--all` 77 OK/7 bekannte
  Grenzen, lint 0 Fehler. **CI success 4/4** (Run 46824691272).
- Betroffene Stellen: `game/engine/shop.rb`, `game/engine/scene_shop.rb`,
  `game/engine/xp_scenes.rb` (Warentyp), `game/engine/rgss.rb` (ID-Grenze),
  `game/engine/rgss_data.rb` (`DataArray`, Armor-`kind`/`mdef`, Klassen-Sets),
  `game/engine/xp_boot.rb` (Ausrüstungsleser, `equippable?`).
- Offen: Windows-Sichtprüfung der Fenster (kopflos ist der Text geprüft, nicht
  die Pixel).
- Nachtrag (erledigt): Die englischen XP-Standardtexte sind jetzt Daten.
  `RPG::System::Words` hat 41 Felder (20 XP-Namen + 21 Rune3D-eigene) mit
  deutschen Vorgaben; 13 XP-Defaults lesen `$data_system.words` (24
  Ersetzungen), `database.json` → `system.words` überschreibt sie, F9 zeigt
  das Feld am Ende des Registers System. Neue Felder werden dort immer
  ANGEHÄNGT, weil die Feldindizes positionsabhängig sind.
  `tools/xp_defaults_ship.rb` frischt die mitgelieferten Defaults 000–088 auf
  und bewahrt dabei Projekt-Skripte und ein projekt-eigenes 089 (idempotent,
  `.bak`); `XPScriptsImport.merge` überschreibt nie. Geprüft mit
  `tools/xp_words_test.rb` (19 Prüfungen, auch „die Fenster zeichnen den
  Wortschatz wirklich").
- Betroffene Stellen: `game/engine/scripts.rb` (Ownership),
  `game/engine/xp_scenes.rb` (`XPDialogBridge`), `game/engine/xp_boot.rb`
  (`install!`), `game/engine/interpreter.rb` (`ware_als_xp`, XP-Zweige,
  Wartelogik), `game/engine/rgss.rb` (`shop_goods`), `game/main.rb`
  (`shop_modal?`/`name_modal?`), `tools/xp_scripts_import.rb`,
  `game/data/scripts.json`, `projekte/dorf/data/scripts.json`.

### [Engine] Spielstand ohne RGSS-Zustand, Slot-Vorschau ohne Gesichter, touch nicht atomar — erledigt (A9)
- Symptom: Gespeichert wurden nur Karte/Position/Schalter/Variablen/Party;
  `$game_system`-Musik/Optionen, Bildschirmton, Wetter und Bilder (231-235)
  gingen beim Laden verloren. Die Slot-Vorschau (`Scene_File`) zeigte nur
  Text, keine Gesichter. `Project.touch` schrieb `system.json` in-place
  (Abbruch konnte eine verkürzte Datei hinterlassen).
- Fix: neues Modul `SaveState` (`game/engine/save_state.rb`) sammelt den
  RGSS-Anteil als JSON-Hash `rgss` (game_system/screen/pictures) und stellt ihn
  beim Laden NACH `enter_map` wieder her; defensiv (`defined?`/`respond_to?`),
  alte Spielstände ohne `rgss` laden weiter. `Project.save_info` liefert
  `faces`, `Scene_File` zeichnet `face_key` (`Textures.draw_image`) oder
  `UI.gesicht`. `Project.touch` liest/parsen unter `flock` und schreibt atomar
  über `write_json` (Temp-Datei + Austausch); `last_played`-Kompatibilität und
  das Überspringen gesperrter/beschädigter Dateien bleiben.
- Betroffene Stellen: `game/engine/save_state.rb` (neu), `game/engine/project.rb`,
  `game/engine/scene_file.rb`, `game/main.rb`, `game/engine/boot.rb`,
  `game/engine/backend.rb`, `tools/save_test.rb`, `tools/project_test.rb`.

### [Engine] Interpreter verschluckte 29 der 30 Registry-Befehle — erledigt (A2/A4)
- Symptom: Karten-Events mit `conditional_branch`, `change_weapons`,
  `scroll_map`, `show_animation`, `game_over` … taten nichts; nur
  `return_to_title_screen` (der letzte Typ der Kette) wirkte.
- Ursache: In Ruby hat jeder `when`-Zweig einen eigenen Rumpf. Die Kette
  `when 'a'` / `when 'b'` / … / `when 'z' then code` führt `code` NUR für `z`
  aus - kein Fall-Through wie in C. Die Tests der Etappe 48 liefen über den
  typisierten `Rpg`-Interpreter und sahen den JSON-Weg nie.
- Fix: jede `when`-Zeile bekommt `then return if runtime_befehl(cmd)`;
  `tools/sync_test.rb` findet leere `when`-Ketten,
  `tools/event_commands_engine_test.rb` fährt alle 30 Typen durch
  `Interpreter#update` und prüft Stichproben mit echter Wirkung.
- Betroffene Stellen: `game/engine/interpreter.rb`, `tools/sync_test.rb`,
  `tools/event_commands_engine_test.rb`.
- Gefunden in: A7 (Character-Bedingung im Dann-Zweig), behoben in A2/A4.

### [Engine] XP-Brücke meldete Erfolg, obwohl nichts lief — erledigt (A2/A4)
- Symptom: Nach einem `game_over`- oder `menu`-Befehl setzte ein folgender
  `switch`/`variable`-Befehl nichts mehr, ohne Fehler.
- Ursache: `XP::Interpreter#update` bricht bei gesetzten Szenen-Flags sofort
  ab. `XPCommandBridge.execute` gab trotzdem den Interpreter zurück (truthy),
  der Engine-Zweig (`xp_ausfuehren(cmd) || …`) wurde übersprungen.
- Fix: `xp_blockiert?` prüft die Flags und liefert `nil`, damit die Engine den
  Befehl selbst ausführt. Zusätzlich `engine_operand?`: Operanden-Quellen
  `self`/`actor`/`enemy`/`character`/`other` liest immer `Operands` (XP kennt
  die Rune3D-Zustände nicht; ein fehlender Gegner wäre dort der Wert 0).
- Betroffene Stellen: `game/engine/xp_command_bridge.rb`.
- Gefunden in: A7 (Gegnerquelle ohne Kampf), behoben in A2/A4.

### [Ruby] CommandValidator + neue Beispielwerte (Etappe 47) — erledigt
- Symptom: Es gab keinen benannten, wiederverwendbaren Validator, der beim Laden
  von Maps/Common Events IDs + Asset-Keys + Block-/Indent-Konsistenz gegen einen
  Datenbank-Index prüft; Beispielwerte waren alt (Tor_Offen/202/Map 12).
- Fix: `command_validator.rb` (Adapter über Loader, `resources_from_database`,
  `validate`/`valid?`, `Rpg.validate_event_commands`); neue Beispielwerte
  (101 Tor_Smaragdwald_Offen, 205 Alchemie_Punkte, Map 7 (14,22),
  bgm_ancient_citadel, se_crystal_chime) in Config + Tests + Docs.
- Abdeckung: `tools/event_command_validator_test.rb` 13/0 (via test_all im CI);
  test 107/0, arch 1542/0, engine 110/0, json 1031/0, catalog 32/0, settings 29/0.
- Doku: `docs/ETAPPE_47_COMMAND_VALIDATOR.md`.
- Betroffene Stellen: `game/engine/rpg/event_commands/command_validator.rb`,
  `event_commands.rb`, `rpg.rb`, `game/config/event_commands.json`,
  `tools/event_commands_*_test.rb`, `tools/event_command_validator_test.rb`.

### [Editor] Zweige/leere Slots anklickbar zum Einfügen (F6) — erledigt (Etappe 46)
- Symptom: „Dann:“/„Sonst:“-Kopfzeilen und leere Zweige waren nicht sinnvoll
  anklickbar; Einfügen lief nur über die Befehlstyp-Combo + „Einfügen“, leere
  Zweige hatten keine sichtbare Zeile.
- Fix: `ev_flatten_empty` hängt je leerem/fehlendem Zweig eine Leer-Zeile
  `(leer - hier einfuegen)` an; Doppelklick auf insertable Kopfzeile/Leer-Zeile
  öffnet den XP-Picker und fügt in diesen Zweig ein; Doppelklick auf Befehl
  bearbeitet weiter. Ziel-Label nennt Doppelklick. Schutz nicht insertbarer
  Zweige unverändert. Serialisierung bleibt `event_command_prepare`.
- Abdeckung: Cross-Kompilat sauber; json_test 1031/0, catalog 32/0, settings 29/0,
  arch 1542/0, engine 110/0; Hygiene unauffällig.
- Doku: `docs/ETAPPE_46_BRANCH_INSERT_SLOTS.md`.
- Betroffene Stellen: `src/editor/editor_main.cpp`.
- Offen für den Windows-Rechner: Sicht-/DPI-Test.

### [Editor] XP-Einstellfenster je Befehl, nummerierte Listen, Asset-Ordnerwahl, XP-Befehlsliste — erledigt (Etappe 45)
- Symptom: F6 hatte nur Freitextfelder; Schalter/Variable mussten eingetippt
  werden, Audio/Bilder likewise; die Befehlsliste war nicht XP-artig bedienbar.
- Fix: Einstellfenster je Befehl (`event_command_settings_win.h` + portables
  Schema `event_command_settings.h`); nummerierte Register 1..999 für
  Schalter/Variablen (`event_numbered_registry.h`, `database.json`); Ref-Auswahl
  aus der Datenbank; Asset-Ordnerwahl mit Kopie ins Projekt
  (`event_asset_browser_win.h`); Befehlsliste Klick/Doppelklick/Rechtsklick-Menü;
  Picker öffnet beim Übernehmen das Einstellfenster. Serialisierung bleibt
  `event_command_prepare` (verlustfrei, Engine-lesbar).
- Abdeckung: `tools/event_command_settings_test.cpp` (29/0, CI `-Werror`);
  Cross-Kompilat sauber; json_test 1031/0, befehle_test 0, arch 1542/0, engine 110/0.
- Doku: `docs/ETAPPE_45_COMMAND_SETTINGS_UI.md`.
- Betroffene Stellen: `src/editor/editor_main.cpp`, `event_command_dialog_win.h`,
  `event_command_settings.h/.h_win`, `event_numbered_registry.h`,
  `event_asset_browser_win.h`, `.github/workflows/ci.yml`.
- Offen für den Windows-Rechner: Sicht-/DPI-Test (siehe Doku).

### [Editor] F6 zeigt den XP-Bauplan der drei Tabs — erledigt (Etappe 44)
- Symptom: Der Event-Editor nutzte weiter seine eigene flache Befehlsliste; die
  drei XP-Tabs mit je zwei Spalten und zwei Abschnitten gab es nur als Daten
  (`Rpg::EventCommands::Layout`) und als Tabelle in der Doku.
- Fix: F6 bekommt neben der Befehlstyp-ComboBox einen „XP…“-Button, der einen
  eigenen Dialog mit **drei Registerkarten** öffnet (je zwei Spalten, zwei
  Abschnitte, 90 Befehle in XP-Reihenfolge). Portabler Katalog
  `src/editor/event_command_catalog.h` (generiert aus `layout.rb` über
  `tools/gen_event_command_catalog.rb` + `.py`), Geometrie
  `event_command_layout.h`, Win32-Dialog `event_command_dialog_win.h`.
  „Übernehmen“ stellt die ComboBox auf den passenden Event-String. 60 Befehle
  sind verdrahtet, 30 als „vorbereitet“ gekennzeichnet (Rpg-Schicht führt sie,
  das Karten-Event noch nicht — siehe Etappe 43).
- Abdeckung: `tools/event_command_catalog_test.cpp` (32 Prüfungen, 0 Fehler,
  CI-Schritt mit `-Werror`); Cross-Kompilat des Editors sauber; `json_test`
  1031/0, `befehle_test` 0 Fehler, `event_commands_arch_test` 1542/0.
- Doku: `docs/ETAPPE_44_EVENT_COMMAND_TABS_UI.md`.
- Betroffene Stellen: `src/editor/editor_main.cpp`,
  `src/editor/event_command_catalog.h`, `event_command_layout.h`,
  `event_command_dialog_win.h`, `.github/workflows/ci.yml`.
- Offen für den Windows-Rechner: Sicht-/DPI-Test (96/120/144/192 DPI,
  Tab-Umbruch, Übernehmen). CI-Grün ersetzt keinen interaktiven GUI-Test.

### [Ruby] Event-Command-Ports sind nicht an das laufende Spiel angeschlossen — erledigt (Etappe 43)
- Symptom: `Rpg::EventCommands` führte alle 90 XP-Befehle typisiert aus, aber
  gegen Null-/Memory-/Recording-Adapter. Ein `play_se` oder `change_hp`
  veränderte das laufende Spiel nicht.
- Fix: `game/engine/rpg/event_commands/engine_ports.rb` — 19 Adapter auf
  `GameState`, `Party`, `Battle`, `$game_system`, `$game_temp`, `Pictures`,
  `ScreenFx`, `Weather`, `Fade`, `Mover`, `Shop`, `NameInput`, `MessageWindow`,
  `Interpreter`, `Game`. Factory `Rpg.build_engine_event_interpreter`.
  Blockierende Fenster (Wahl/Zahl/Taste/Laden/Name) warten frame-weise und
  werden erneut gelesen (`Result.wait(:ui, erneut: true)`). Was die Engine
  nicht kann, meldet `EnginePorts.fehlt` ins Log und in eine Liste.
  Kleine Engine-Erweiterungen: `Battler#remove_state/#clear_states`,
  `Interpreter#choose/#choice_index/#number_input`.
- Abdeckung: `tools/event_commands_engine_test.rb` (163 Prüfungen, 0 Fehler),
  `event_commands_arch_test` 1542/0, `event_commands_test` 107/0.
- Doku: `docs/ETAPPE_43_ENGINE_PORTS.md`.
- Betroffene Stellen: `game/engine/rpg/event_commands/engine_ports.rb`,
  `game/engine/rpg.rb`, `game/engine/battle.rb`, `game/engine/interpreter.rb`.

### [Engine] Esc-Menü kann über offenem Textfenster aufgehen — erledigt (Runde 16, Z5)
- Symptom: Während ein Event-Text offen ist, öffnet Esc das Pause-Menü über
  dem Text; nach Schliessen des Menüs liegt das Textfenster wieder darunter.
  (Die Physik-Pause von F5 greift in beiden Fällen korrekt.)
- Ursache: `Game.update` prüfte Esc/`@menu` VOR `@interpreter.update(dt)`
  ohne `busy_text?/busy_choices?`-Sperre. XP lässt `Scene_Menu` bei
  `message_window_showing` nicht zu.
- Fix: `Game.eingabe_offen?` (Text/Wahl/Zahl) sperrt das Menü-Esc-Öffnen
  in `game/main.rb`; zugleich gehört Esc damit der Wahl-/Zahlen-Eingabe
  (cancel-Abbruch wirkt, Z5). Abdeckung: runtime_boot-Checks „Z5: Esc
  während Wahlfenster/Zahleneingabe".
- Betroffene Stellen: `game/main.rb` (Menü-Esc-Block, `eingabe_offen?`).

### [Ruby/Editor/Engine] Fehlende JSON-Standardbibliothek — implementiert (19x)
- Symptom: `game/editor/boot.rb` → `textures.rb` meldete `LoadError: json`.
- Ursache: DLLs wurden kopiert, die Ruby-Standardbibliothek nicht; feste
  `C:/Ruby34-x64`-Pfade und ein CI-`RUBYLIB` verdeckten die Lücke.
- `build.ps1` liefert die passende Bibliothek inkl. nativer JSON-Module aus;
  die VM bevorzugt diese und weist unvollständige Pakete zurück. Ein Dialog
  macht Fehler beim Editor-Boot sichtbar. Tests und Artefakt wurden ergänzt;
  aktuellen Windows-CI-Lauf prüfen. Zielrechner-Live-Test bleibt oben offen.
- Betroffene Stellen: `build.ps1`, `src/ruby/vm.cpp`,
  `src/editor/editor_main.cpp`, `.github/workflows/ci.yml`, `tools/`.

### [Editor] XP-orientiertes Hauptfenster und Karten — implementiert (19w)
- Palette über Kartenbaum, verstellbare Trennleiste, skalierte Toolbar,
  scrollbare Seitenleisten und zentrale 3D-Ansicht; bestehende Kartenaktionen
  bleiben an Auswahl, Projekt und Datei gebunden. Der interaktive Windows-/
  DPI-/Hardwaretest bleibt als eigener offener Eintrag oben bestehen.
- Betroffene Stellen: `src/editor/editor_main.cpp`, `main_layout.h`,
  `main_panel_win.h`, `main_tree_win.h`, `tools/json_test.cpp`.

### [Engine] Kampfzustand und gezielte Items — implementiert (19v)
- HP/MP verwenden die Party als einzige Quelle; aktuelle und maximale Werte
  bleiben erhalten, KO bleibt KO. Ein aktiver Kampf kann nicht ersetzt werden.
- Itemzielwahl für Party-Helden inklusive KO, Abbruch ohne Verbrauch,
  Reservierung pro Runde und erneute Wirkungs-/Bestandsprüfung bei Ausführung.
  Verlorene Ziele bei Angriffen fallen auf lebende Gegner zurück. Script-/
  RGSS-Helfer akzeptieren ein optionales Ziel; der alte zielose Leader-
  Fallback bleibt kompatibel und kann bei voller Party ein Item verbrauchen.
- Esc wird im Kampf nicht vom Weltmenü abgefangen. Flucht, KO, Game Over,
  Titel/Kartenwechsel, F5 und Playtest-Fehler räumen Aktionen/Pause auf.
- `battle_state_test.rb`, `battle_test.rb`, `party_test.rb`, `rgss_test.rb`,
  `encounter_test.rb` und `runtime_boot_test.rb` sichern die Logik ab. Die
  Inputattrappe berücksichtigt Halten/Loslassen; der Bootstrap prüft ein
  Kampf-Item und echtes Slot-Datei-I/O in einer temporären Projektkopie.
  Auf `b2f34df` war [CI 45192650255](https://github.com/Kenk-JADev/Game_Engine-V2/actions/runs/45192650255)
  grün, Windows-Ruby 29/0/0. Der interaktive Windows-Test bleibt oben offen.
- Betroffene Stellen: `game/engine/{battle,party,rgss,scripts}.rb`,
  `game/main.rb`, die genannten Tests und `docs/WINDOWS_BATTLE_LIVE_TEST.md`.

### [Editor/Engine] F4 startet die gewählte Karte — implementiert (19u)
- RuneEditor speichert die aktive Karte, prüft die unveränderte Auswahl
  und übergibt Projekt und Karten-ID UTF-16-sicher an Rune3D. Ohne gewählte
  Karte bleibt es beim Projektstart; mit ungültiger oder nicht eindeutig
  lesbarer Auswahl erscheint ein Fehler statt einer anderen Karte.
- F5 im Playtest liest die gewählte Karte erneut. Auch wenn das Projekt beim
  Start fehlte, behält F5 die Vorgabe für einen erneuten Versuch im selben
  Projekt. Eine manuelle Projektwahl nach dem Titelbildschirm entfernt sie.
  `Game.change_map`, Terrain, Events und Begegnungen bleiben regulär aktiv.
  `MapCheck` berücksichtigt auch `.JSON` und ignoriert Kartenverzeichnisse.
- `windows_path_test.cpp` prüft Parser, Validierung, Unicode, Prozessstart
  und geerbte Umgebung; `embedded_texture_test.cpp` die Ruby-Umgebung;
  `runtime_boot_test.rb` prüft getrennte Projekt-/Kartenszenarien mit echten
  Ruby-Scripts und nativen Attrappen. [CI 45183821663](https://github.com/Kenk-JADev/Game_Engine-V2/actions/runs/45183821663)
  auf `bc237b3` ist grün; der Live-Test oben bleibt offen. Keine Sandbox und
  kein Hardware-/GUI-Nachweis.
- Betroffene Stellen: `src/editor/{editor_main.cpp,playtest_win.h}`,
  `src/core/{win_component,win_project_cli}.h`, `src/main.cpp`,
  `game/{main.rb,engine/data.rb,engine/launcher.rb,engine/mapcheck.rb}`
  und die genannten Tests (einschließlich `mapcheck_test.rb`).

### [Engine] Eingebauten Szeneneditor aus Rune3D entfernt — implementiert (19t)
- `RuneEditor.exe` bleibt das Bearbeitungsprogramm. Der frühere Ruby-Editor,
  sein F4-Modus und der interne Playtest-Zyklus wurden aus Rune3D entfernt;
  F4 bietet im Spiel keine eingebaute Kartenbearbeitung. Start eines separaten Spielprozesses
  per F4 im RuneEditor bleibt erhalten.
- `MapObjects` baut Prefabs für Spiel und Launcher, mit Bodenhöhe, Material,
  Animationen und Physik. Die bekannten Knotennamen `ed_*` bleiben erhalten;
  Zuordnung und Wiederaufbau verwenden tatsächliche Knotenidentitäten statt
  fremde Script-Nodes wegen ihres Namens zu löschen. `Game.change_map` bleibt.
- Tests: `map_objects_test.rb` (echte Ruby-Szene/Physikattrappe),
  `runtime_boot_test.rb` (echter Bootstrap/Launcher/F5 in temporärer Kopie,
  native APIs als Attrappen), `encounter_test.rb` (Spielablauf/Kampf/F4).
  CI auf `c7b2f5d`: [Lauf 45178315607](https://github.com/Kenk-JADev/Game_Engine-V2/actions/runs/45178315607) grün; grafischer Windows-/Hardwaretest steht aus.
- Betroffene Stellen: `game/engine/{boot,launcher,map_objects,prefabs}.rb`,
  `game/main.rb`, `tools/{map_objects,runtime_boot,encounter}_test.rb`.

### [Editor] F9-/Karten-Dateikonfliktfenster — implementiert (19s)
- Zuvor konnten Änderungen zwischen Konfliktvergleich und Ersetzen/Löschen
  verloren gehen. Karten laden/anlegen/speichern/löschen und F9 laden/
  speichern nutzen nun `document_store_win.h` und den geprüften Projektanker.
- Beobachtung hält eine Datei-ID über die Rückfrage; danach werden ID und
  Bytes unter einer Schreib-/Löschsperre erneut geprüft. Neuanlage und
  Promotion ersetzen kein fremdes Ziel; Löschen betrifft nur das geprüfte
  Handle. Blockierte Rücksetzung meldet beide möglichen Wiederherstellungs-
  namen. F9-Datenrückfragen sperren andere Editorfenster.
- Windows-CI für `6a3b8e1`, Lauf 45175342986: 58 Dateiprüfungen/0 Fehler;
  alle vier Jobs grün. Grenzen und fehlender GUI-Test stehen oben.
- Betroffene Stellen: `src/editor/document_store_win.h`, `editor_main.cpp`,
  `src/core/project_assets_win.h`, `tools/document_store_test.cpp`, `build.ps1`.
- Gefunden in: Etappe 19o.3 (F9), 19o.4 (Karten).

### [Editor/Engine] Projekt-Dateipfade mischen System-Codepage und UTF-8 — implementiert (19r)
- Symptom/Ursache: Die frühere Wurzelsuche und die Projekt-/Kartenscans
  benutzten Win32-A-Dateinamen, während F9 den zusammengesetzten Pfad als
  UTF-8 interpretierte. Fremd angelegte Unicode-Namen konnten dadurch
  verstümmelt sein oder nicht geöffnet werden.
- Lösung: Anders als der ursprüngliche Vorschlag „Ende-zu-Ende UTF-16“
  halten C++/Ruby und JSON Pfade intern als gültiges UTF-8; an Windows-
  Grenzen erfolgt strikte, verlustfreie Konvertierung nach/von UTF-16.
  Wurzelsuche, Projekt-/Kartenscan, Dateizugriffe/F9, Materialstore,
  Projektmerker, CLI/Umgebung, Ruby-Skripte, F4 und Screenshots nutzen den
  Vertrag. Lange Projektlistenzeilen werden dynamisch gelesen; temporäre
  Karten-/F9-Dateien haben kurze Namen. Ungültiges UTF-8/UTF-16 wird
  abgewiesen bzw. bei Verzeichniseinträgen übersprungen.
- Das eingebettete Ruby muss seine externe und Dateisystemkodierung selbst
  initialisieren: Der erste 19r-CI-Lauf fiel bei Unicode-Verzeichnislisten
  aus, da `ruby_init()` nicht die normale Optionsinitialisierung ausführt.
  `vm.cpp` setzt UTF-8 und lehnt einen anderen Dateisystem-Alias ab.
- Belegt: Windows-2022-CI für `ae0cfe6`, Lauf 45169345662, alle Jobs grün;
  `windows_path_test.cpp` 28/0, Material 57/0, WARP 36/0, echte Ruby-/WARP-
  Brücke 28/0, Ruby-Suiten 27/0. GUI und allgemeine Langpfade bleiben
  ausdrücklich offen (siehe Eintrag oben).
- Betroffene Stellen: `src/core/{win_path,win_project_cli,project_assets_win}.h`,
  `src/editor/{project_scan_win,playtest_win,database_file_win,atomic_file_win}.h`,
  `src/editor/editor_main.cpp`, `src/main.cpp`, `src/ruby/vm.cpp`,
  `game/main.rb`, `tools/windows_path_test.cpp`.
- Gefunden in: Prüfung zu 19o.4; gezielte Behebung in 19r.

### [Editor/Engine] Terrain-/Atmosphärengrenzen und Vorschau — implementiert (19p)
- Der Terrainplan prüft Maße, Seitenverhältnis, Auflösung, Seed, Amplitude,
  Pinsel-/Flächenwerte und Arbeitsbudgets vor Cast, Schleifen und Meshbau.
  Ungültige oder zu teure Kartenwerte bleiben im JSON; die Vorschau wird
  geleert und der Grund steht dauerhaft in Status/F10. Für Kachelgröße und
  Atmosphäre gibt es gewarnte Ersatzwerte. F2/F7 bewahren unberührte und
  uneindeutige Altdaten; das Ersetzen ungültiger F7-Werte erfordert Zustimmung.
- Der Editor lehnt Pfade und Windows-Gerätenamen als RGBA-Dateinamen ab.
  19p war nur ein lexikalischer Schutz; 19q ergänzt handle-relative
  Reparsepunkt-/Konfliktprüfungen für Materialdateien (Grenzen oben).
- Der Atlas hat höchstens 1024 64×64-Zellen, nutzt einen privaten Slot und
  cacht unveränderte Inhalte; auch erneut registrierte Texturen behalten
  ihren Namens-Slot. Fehlen Atlas/Basiszelle, bleibt Einzeltextur-Terrain;
  fehlende Flächentexturen verwenden die Basis. Atlas-UV werden nicht mehr
  versehentlich doppelt skaliert. Höhenpinsel bleiben beim Ruby-Karten- und
  Editor-Neuaufbau erhalten; Wetterpartikel sind auf Intensität 10 begrenzt.
- Lokal: C++-Release und Sanitizer, portable Terrain-/Formularfälle,
  Ruby-Tests und Brücken sowie Win64-Cross-Kompilierung. Ein echter
  Windows-GUI-/D3D-/GPU-Lauf und native Binding-Fehlerpfade bleiben offen;
  Tests und konkreter Plan stehen im Handoff. Andere Projektdateien sind
  ausdrücklich nicht pauschal geschützt (siehe offene Einträge oben).
- Betroffene Stellen: `src/world/{terrain_limits,terrain,atlas}.*`,
  `src/gfx/renderer.*`, `src/editor/{terrain_preview,tile_form,map_props_form}.h`,
  `src/editor/editor_main.cpp`, `src/ruby/vm.cpp`, `game/engine/terrain_api.rb`,
  `game/engine/{weather,mapcheck}.rb`, `game/main.rb`, `tools/terrain_test.cpp`.
- Gefunden in: Prüfung zu Etappe 19o.4; gezielte Behebung in 19p.

### [Editor] F6-Fenster auf kleinen Arbeitsflächen erreichbar — implementiert (19o.6)
- Das frühere feste 1000×730-Fenster konnte unterhalb der Arbeitsfläche
  liegen. Jetzt werden Fenstergröße und Position auf den aktuellen Monitor
  begrenzt; das Fenster ist größenänderbar und der Inhalt zweiachsig
  scrollbar. Fokuswechsel führen den Ausschnitt nach, DPI-Wechsel skalieren
  Schrift und Control-Geometrie. Listen/Combos bleiben direkte Dialogkinder.
- Portable Tests prüfen die tatsächlichen Control-Koordinaten und simulieren
  kleine Ausschnitte, mehrere DPI-Stufen und negative Monitorkoordinaten.
  Windows-Tests verwenden unsichtbare Win32-Controls; das ist kein echter
  Desktop-/DPI-Livetest. Dieser bleibt im Live-Test-Eintrag ausdrücklich offen.
- Betroffene Stellen: `src/editor/event_layout.h`, `event_view_win.h`,
  `editor_main.cpp`, `tools/json_test.cpp`, `build.ps1`.
- Gefunden in: F6-Audit zu Etappe 19o.5.

### [Editor] F6 schreibt unberührte Felder um — erledigt (19o.5)
- `event_form.h` liest ohne Mutation und bereitet Event-, Seiten- und
  Befehlsänderungen gemeinsam auf Kopien vor. Nur geänderte Felder werden
  ersetzt; unberührte Zahlen, Typen, Zusatzdaten und Zweige bleiben erhalten.
- Altseiten werden erst bei Bedarf materialisiert; ursprüngliche Top-Level-
  Daten bleiben erhalten. Uneindeutige oder beschädigte Strukturen werden
  geschützt, destruktive Änderungen und Wahlzweig-Neuzuordnung bestätigt.
  Ungültige Eingaben blockieren die gesamte gemeinsame Übernahme.
- Offene Entwürfe vor Auswahlwechsel, Schließen, Karten-/Projektwechsel und
  Speichern klären; verschachtelte Befehle werden über Pfade statt dauerhafte
  JSON-Zeiger adressiert. Neue Events/Kopien erhalten eindeutige darstellbare
  Namen, integergenaue Positionsverschiebung und Warnung bei fehlgeschlagener
  Verschiebung. Umbenennen warnt vor alten Spielstand-/Self-Switch-Schlüsseln;
  eine zu kleine Ziffernzahl klemmt den Startwert nicht still.
- Tests: portable C++-Suite, Sanitizer, Win64-Cross-Kompilierung,
  Ruby-Tests und C++/Ruby-Event-Brücke. Echter Windows-GUI-/DPI-Test bleibt
  offen (siehe Live-Test-Eintrag und Handoff). Event-Undo ist seit Runde 19
  vorhanden (Karten-Schnappschuss, siehe Editor-Eintrag oben).
- Betroffene Stellen: `src/editor/event_form.h`, `editor_main.cpp`,
  `tools/json_test.cpp`, `tools/event_bridge_check.rb`, `tools/sync_test.rb`.

### [Editor] Objektformular schreibt unberührte Felder um — erledigt (19o.4)
- Das portable `object_props_form.h` bereitet X/Z, Grad-Drehung und
  Material transaktional vor. Unveränderte Integer-/Floatwerte, Y, fehlende
  Felder und Zusatzdaten bleiben erhalten; ungültige Eingaben blockieren
  alles. Doppelte/nicht darstellbare Felder sind gesperrt, problematische
  Ersetzungen verlangen Zustimmung. Kein Undo bei unverändertem Formular.
- Ausstehende Eingaben werden vor Auswahl-/Karten-/Projektwechsel und
  Objektaktionen geklärt; Strg+S bezieht sie ein. ListView/TreeView-
  Aktionen und Rückfragen werden gegen Reentranz abgesichert. F3/F5 und
  Drag berücksichtigen das Formular; Drag behält unberührte Achsen und
  stellt beim Zurückziehen den ursprünglichen Zahlentyp wieder her.
- Sicheres Kartenladen prüft JSON/Unicode, Serialisierbarkeit und das
  `objects`-Array, ohne andere doppelte Schlüssel zu entfernen. Ungültige
  oder extreme Objektkoordinaten werden nicht gerendert/gepickt.
- Kartenspeichern vergleicht Dateibytes und ersetzt das Ziel erst nach
  vollständigem Schreiben einer temporären Datei. Bei externer Änderung
  oder Löschung wird gefragt; Karten-Löschen prüft externe Änderungen,
  Neuanlage überschreibt keine zwischenzeitlich angelegte Datei. Der
  Vergleich ist keine durchgehende Sperre (separater Backlog-Eintrag).
- Tests: `tools/json_test.cpp`, ASan/UBSan und Win64-Cross-Kompilierung;
  Windows-CI prüft die gemeinsame Dateihilfe kopflos. Der grafische
  Windows-Live-Test steht aus. F6 ist seit 19o.5 geschützt; der gezielte
  Terrain-/Atmosphärenschutz ist seit 19p implementiert (siehe oben).
- Betroffene Stellen: `src/editor/{object_props_form,map_document,json_validation,text_validation,atomic_file_win}.h`,
  `src/editor/editor_main.cpp`, `src/editor/placement_dialog.h`.

### [Editor] F9 schreibt unberührte Werte und verliert Gold — erledigt (19o.3)
- Das portable `database_form.h` übernimmt nur geänderte Felder; große
  Ganzzahlen, präzise Floats, optionale und unbekannte Werte bleiben
  erhalten. Gold funktioniert auch ohne Auswahl; ungültige Eingaben
  verhindern die gesamte Übernahme. Uneindeutige Gegnerlisten und kaputte
  Sammlungen werden nur nach Rückfrage ersetzt, Löschung wird bestätigt.
- Fehlerhafte/unlesbare Datenbankdateien werden nicht durch leere ersetzt;
  Änderungen durch andere Programme vor dem Speichern lösen eine Rückfrage
  aus. Speichern nutzt eine temporäre Datei; Schließen/Neu laden fragen
  bei ungespeicherten Änderungen. Das frühere Konflikt-Zeitfenster wird seit
  19s durch die separat dokumentierte Handle-Transaktion geschützt.
- Tests: `tools/json_test.cpp`, Win64-Cross-Kompilierung und Ruby-Suite;
  grafischer Windows-Live-Test steht aus.
- Betroffene Stellen: `src/editor/database_form.h`, `editor_main.cpp`.

### [Editor] Bearbeitete Block-Zonen verlieren Zusatzfelder — erledigt (19o.2)
- F2 zeigt temporäre Zeilenmarken; beim Ändern oder Umordnen bleiben
  Zusatzdaten und unberührte Koordinaten exakt bei der richtigen Zone.
  Neue Zeilen ohne Nummer; Entfernen/Ersetzen nach Rückfrage. Fehlerhafte
  Eingaben verhindern die gesamte F2-Übernahme; alte kaputte Einträge
  können unverändert erhalten werden. F6 vor F2 schließen (Formularzustand).
- Tests: `tools/json_test.cpp`; grafischer Windows-Live-Test steht aus.
- Betroffene Stellen: `src/editor/blocked_form.h`, `map_props_form.h`,
  `editor_main.cpp`.

### [Editor] Große JSON-Ganzzahlen beim Laden und Speichern gerundet — erledigt (19o.1)
- `JsonValue` bewahrt Dezimalstellen beliebig großer Integer-Tokens,
  einschließlich negativer Zahlen und solcher außerhalb des double-Bereichs.
  Geänderte Werte ersetzen ihren Token, Duplizieren inkrementiert ganze
  Koordinaten exakt; die numerische Rechensicht bleibt eine double-Näherung.
  Seit 19o.5 schreibt F6 unberührte Formularanzeigen nicht mehr zurück.
- JSON-Zahlengrammatik wird strikt geprüft; neue numerische Ganzzahlen werden
  ohne überlaufenden long-long-Cast geschrieben. Ruby-Brücke prüft Typ und
  Inhalt mit großen synthetischen Integern. Encounter-Eingaben sind weiterhin
  auf 2^53−1 begrenzt.
- Betroffene Stellen: `src/editor/json.{h,cpp}`, `number_format.h`,
  `tools/json_test.cpp`, `tools/json_bridge_check.rb`.

### [Editor] NPC-Editor / Platzier-Tool mit X/Y/Z und Text — erledigt (19n)
- F5: NPCs, Schild-Events und Prefab-Objekte anlegen, bearbeiten und
  löschen; Wegpunkte, Text, Bodenversatz, letzte Cursorposition und
  validierte Eingaben. Änderungen werden transaktional übernommen.
- Laufzeit: Y-Bodenversatz für NPCs/Objekte, Schilder als Aktions-Events,
  NPCs per E und Mausklick ansprechbar; bestehende Befehle bleiben erhalten.
- Tests: C++-Formularmodell, NPC-/Prefab-/MapCheck-Tests und echte
  Game.update-Integration. Grafischer Windows-Live-Test steht noch aus;
  3D-Direktmanipulation und komplexe NPC-Befehle siehe Ausbau-Eintrag oben.
- Betroffene Stellen: `placement_form.h`, `placement_dialog.h`, `editor_main.cpp`,
  `game/engine/{npc,event,prefabs,mapcheck,map_objects}.rb`, `game/main.rb`.

### [Editor] Zufallskämpfe pro Karte bearbeiten — erledigt (19m)
- Wunsch: Truppen und mittlere Schrittzahl ohne JSON-Handarbeit über F2
  einstellen, mit Zugriff auf gespeicherte F9-Truppen.
- Umsetzung: F2-Auswahl mit Hinzufügen, F9 öffnen/Neu laden und frei
  editierbarer Zeilenliste; Mehrfacheinträge gewichten, leere Liste
  deaktiviert. Schrittzahl prüfen (leer = 30, sonst 1 bis 2^53−1).
  Unbekannte Truppen und nicht darstellbare Altwerte erfordern Bestätigung;
  ungültige Eingaben ändern die Karte nicht. OK übernimmt in den Speicher,
  Strg+S speichert. Kartenbaum/Projektwechsel sind während F2 gesperrt;
  ein offenes F9 muss vor dem Projektwechsel gespeichert und geschlossen
  werden, damit seine Projekt-Datenbank nicht versehentlich überschrieben wird.
  Unbearbeitete Encounter- und allgemeine Kartenfelder bleiben erhalten;
  `g.objects` wird nach Wurzeländerungen neu gebunden.
- Tests: `tools/json_test.cpp` prüft die portable Formularlogik,
  Demo-Datenbank, JSON-Roundtrip, Fehlerfälle und unveränderte Felder.
  Der Windows-Build läuft in CI; ein grafischer F2-Live-Test steht noch aus.
- Betroffene Stellen: `src/editor/{editor_main.cpp,encounter_form.h,
  map_props_form.h}`, `tools/json_test.cpp`, `README.md`.

### [Engine] Zufallskämpfe beim Laufen — erledigt (19l)
- Wunsch: eine Lücke des Kampf-Grundgerüsts (19i) schließen - Kämpfe
  gab es nur per Event-Befehl, Karten konnten keine Kämpfe auslösen.
- Umsetzung: optionales Karten-JSON `"encounters": {"troops": [...],
  "steps": 30}`; RGSS-Kartenwerte und XP-Würfel `rand(n)+rand(n)+1`.
  Boden-Schritte zählen herunter; bei 0 und freier Spielwelt startet ein
  zufälliger Kampf. Events haben Vorrang; F4 hat seit 19t im Spiel keine
  Editorfunktion mehr. Fehlgeschlagene Kämpfe werden erst beim nächsten
  Schritt erneut versucht.
  Kaltstart, F5 und Kartenwechsel würfeln korrekt; Karten-, Event-, RGSS-
  und Script-Teleports werden nicht als Schritt gezählt. MapCheck und der
  C++-Editor prüfen dieselben
  Strukturregeln; ungültige IDs werden übersprungen, ungültige Schrittzahlen
  fallen auf 30 zurück. Die Demo-Vorlage hat passende Truppen.
- Tests: `encounter_test.rb` testet Spielstart, Kartenwechsel, tatsächliche
  Kampfstarts und Sperren; `rgss_test.rb`, `mapcheck_test.rb` und der
  C++-Logiktest `json_test.cpp` prüfen Zähler und Datenvalidierung.
- Grenzen: keine Kampf-BGM/-Bilder, keine Gebiets-Tabellen wie XP.
  Bestehende Projekte werden nicht automatisch mit Gegnern/Truppen und
  Encounters versehen. Das F2-Editorfeld kam in Etappe 19m hinzu.
- Betroffene Stellen: `game/engine/{rgss,mapcheck,interpreter,scripts}.rb`, `game/main.rb`,
  `src/editor/{editor_main.cpp,encounter_check.h}`, `game/data/maps/dorf.json`,
  `tools/{encounter_test,rgss_test,mapcheck_test}.rb`, `tools/json_test.cpp`.

### [Engine/Editor] Passierbarkeit rund gemacht — erledigt (19k.3)
- Wunsch: die 19k.2-Restlücken schließen (NPCs/Routen liefen durch Zonen,
  `passable?` kannte keine Objekt-Kollision) - eine Quelle statt drei
  eigener Prüfungen.
- Umsetzung: `game/engine/passage.rb` (`Passage.zonen/zone?/hindernis?/
  blockiert?`), Physik `solid_at(x,y,z)` + Binding `Rune::Physics.
  solid_at?`, Tastpunkte über der Steiggrenze (0.45/1.2 bei kMaxStep 0.35);
  `passable?`/`$game_map.blocked?` delegieren an Passage; NPC stösst an und
  überspringt blockierte Wegpunkte; `Mover.bewege` bricht den Schritt an
  Wänden ab (auch Spieler-teleport); Start-in-Zone-Warnung in `enter_map`;
  MapCheck-Lage-Warnungen (Start/Event/NPC/Wegpunkt) + C++-Parität
  (`blocked_zone_at` im issues_scan_map).
- Tests: neu `tools/passage_test.rb`, plus Checks in rgss_test, npc_test,
  move_route_test, mapcheck_test.
- Grenzen: NPCs weichen nicht aus (kein Pfad um die Wand), Routen rutschen
  nicht an Wänden entlang, `hindernis?` tastet zwei feste Höhen.
- Betroffene Stellen: `game/engine/{passage,rgss,npc,mover,mapcheck,boot}.rb`,
  `game/main.rb`, `src/world/physics.{h,cpp}`, `src/ruby/vm.cpp`,
  `src/editor/editor_main.cpp`, `tools/*_test.rb`.

### [Engine/Editor] Passierbarkeits-System: Block-Zonen — erledigt (19k.2)
- Symptom (alt): Spieler läuft überall, wo kein `solid`-Objekt steht;
  Zonen/Flächen waren nicht blockierbar.
- Umsetzung: Karten-Schlüssel „blocked" ([{x,z,w,h}], Mitte/Größe in Metern)
  = unsichtbare Wände über alle Höhen; Physik (add_blocked/overlaps_any),
  Ruby-Bindings, enter_map-Wiring, `$game_map.blocked?` + `passable?`,
  MapCheck-Regeln + C++-Issues-Parität, Editor: F2-Feld „Block-Zonen" +
  rote Flach-Quader im Viewport. Tests: mapcheck_test (5), rgss_test (8).
- Rest: war „NPC-Pfade/Routen ignorieren Zonen, `passable?` ohne Objekt-
  Kollision" - beides seit 19k.3 erledigt (siehe Eintrag darüber).
- Betroffene Stellen: `src/world/physics.{h,cpp}`, `src/ruby/vm.cpp`,
  `game/main.rb`, `game/engine/{rgss,mapcheck}.rb`,
  `src/editor/editor_main.cpp`, `tools/{mapcheck_test,rgss_test}.rb`.

### [Editor] Datenbank-Dialog: Gegner/Truppen-Tab — erledigt (19k.1)
- Wunsch: Editor-Lücken schließen (User-Auswahl nach 19j); Gegner/Truppen
  (19i) waren bisher nur per JSON-Handarbeit editierbar.
- Umsetzung: vier Reiter (Helden/Items/Gegner/Truppen), feldgesteuertes
  Formular über DB_FIELDS_*-Tabellen (12 Gegner-Felder inkl. drop/drop_rate,
  Truppen-Gegnerliste komma-getrennt), Neu-Defaults je Reiter, unbekannte
  Schlüssel (color/desc/level/exp) bleiben erhalten; sync_test prüft die
  Feldtabellen gegen database.json.
- Betroffene Stellen: `src/editor/editor_main.cpp` (DB-Dialog-Abschnitt),
  `tools/sync_test.rb`, `README.md`.

### [Tests/Doku] Professionalisierungs-Runde: Sync-Test + README-Auffrischung — erledigt (19j)
- Wunsch (User): „Alles anschauen ob man es professionell bessern/einbauen
  kann" — Auswahl per Frage: Professionalisierungs-Runde.
- Umsetzung: `tools/sync_test.rb` (16 Checks) gleicht die Ruby/C++-Doppel-
  definitionen maschinell ab (Befehlstypen inkl. Enum-Reihenfolge und
  Labels, Trigger, Vergleichsoperatoren, Wetter, Self-Switches, Effekte,
  when-Listen des Interpreters, Datenbank-Dialogfelder gegen database.json,
  Gegner/Truppen-Referenzen); README auf den Stand 19d-19i gebracht
  (26 Befehle, Kampf/Routen/Zahleneingabe/Fade/RGSS in der XP-Tabelle,
  Engine-Beschreibung, Test-Tabelle).
- Betroffene Stellen: `tools/sync_test.rb`, `README.md`, `docs/BACKLOG.md`
  (Sync-Eintrag: „maschinell bewacht").

### [Engine/Editor] Zahleneingabe + Kampf-Grundgerüst — erledigt (19i)
- Wunsch: „Ja alles" auf die Roadmap (Bewegungsrouten/RGSS-Vertiefung/
  Zahleneingabe+Kampf), bestätigt per „Beides nacheinander"; Orientierung
  am User-Upload XP-Defaultscript (Window_InputNumber, Scene_Battle).
- Umsetzung: Befehle input_number (25) + battle (26) mit Interpreter-
  Blockade, UI.nummer_eingabe (Zifferntasten/Cursor/Esc-Abbruch),
  battle.rb (Battler, Befehls-/Item-/Ziel-/Aktionsphase, Gegnerzug,
  Sieg mit Exp/Gold/Drop, Niederlage mit gameover bzw. can_lose,
  Flucht 50 %), database.json enemies+troops (4 Gegner, 3 Truppen),
  Editor-Typen + C++-Issues-Scan, MapCheck-Regeln, Context-Helfer battle.
- Grenzen: eigener Offener Eintrag „Kampf-Grundgerüst deckt noch nicht
  alles ab".
- Betroffene Stellen: `game/engine/{battle,interpreter,ui,scripts,mapcheck,
  boot}.rb`, `game/main.rb`, `game/data/database.json`,
  `src/editor/editor_main.cpp`, `tools/{battle_test,script_test,
  mapcheck_test}.rb`.

### [Engine] RGSS an XP-Defaultscripts ausgerichtet — erledigt (19h.2)
- Wunsch (User): „XP-Defaultscript hochgeladen, dies sind die default codes,
  damit kannst du es vielleicht umstellen, besser für das RGSS-Coding."
- Umsetzung: $game_temp komplette XP-Feldliste, $game_system Timer +
  Audio-Delegation + Message-Optionen, $game_screen tone/flash/shake-Zustände
  + weather_type als XP-Zahl, $game_map.valid?, $game_player direction/steps/
  encounter_count, Window_Selectable, Mover mit XP-Schrittnamen/-Codes
  (Aliase für die 19g-Namen), turn_*-Schritte drehen NPC/Kamera echt,
  code-Parameter (switch_on/change_speed/script) inkl. Editor-Wert-3 und
  MapCheck-Warnung, gameover/to_title-Flags aus Game.update beachtet.
- Grenzen: tone/flash/shake werden nicht gemalt (kein Renderer dafür),
  change_graphic/opacity/blending u. a. 2D-Schalter sind No-Ops, Timer hat
  kein HUD - alles im offenen RGSS-Eintrag ergänzt.
- Betroffene Stellen: `game/engine/{rgss,graphics,mover,npc,interpreter,
  scripts,mapcheck}.rb`, `game/main.rb`, `src/editor/editor_main.cpp`,
  `tools/{move_route_test,rgss_test,graphics_test}.rb`.

### [Engine] RGSS-Vertiefung: Sprite/Window/$scene/$game_temp/$data_* — erledigt (19h)
- Wunsch: „Ja alles" auf die Roadmap (19g Bewegungsrouten, 19h RGSS-
  Vertiefung, 19i Zahleneingabe+Kampf); bestätigt per Auswahl „Beides
  nacheinander".
- Umsetzung: `game/engine/graphics.rb` (Bitmap/Sprite/Window/Viewport auf
  den UI-Primitiven, z-sortiertes `Graphics.draw` aus `Game.draw`),
  `$scene` + `Graphics.scene_update` (Scene#main pro Frame, Fehler werfen
  die Szene ab), `$game_temp`, `$data_*` aus database.json/system.json,
  `passable?` echt (Grenzen + 1.2-m-Geländestufe, XP-Richtungen),
  `RGSS.reset!` aus `enter_map` (Sprites/Szene flüchtig).
- Grenzen: bleiben im offenen Eintrag „RGSS-Schicht deckt noch nicht alles
  ab" (Tilemap/Plane, Bitmap-Dateien, Audio-Pitch, freeze/transition,
  Hindernis-Kollision).
- Betroffene Stellen: `game/engine/{graphics,rgss,boot}.rb`, `game/main.rb`,
  `tools/{graphics_test,rgss_test}.rb`.

### [Engine/Editor] Bewegungsrouten (XP Move Routes) — erledigt (19g)
- Wunsch: XP-Features einbauen (User, "Ja alles" auf die Roadmap
  Bewegungsrouten/RGSS-Vertiefung/Zahleneingabe+Kampf).
- Umsetzung: `game/engine/mover.rb` (Schritte up/down/left/right/zufall/
  spieler_nah/spieler_weg/warte, repeat, Routen-Ersetzung, Spieler gleitet
  per teleport, NPC `move_to` + Pfad-Pause), Interpreter-Befehl `move_route`
  (wait blockiert bis zum Ende, repeat+wait warnt statt zu blockieren),
  Editor-Befehlstyp ohne neue Controls, MapCheck-Prüfung, Context-Helfer
  `move_route` (RGSS-Leitlinie), `Mover.reset!` bei Kartenwechsel.
- Grenzen: keine Dreh-Schritte. (Kollisions-/Passierbarkeitsprüfung fehlt
  seit 19k.3 nicht mehr: `Mover.bewege` stoppt an Block-Zonen/Hindernissen.)
- Betroffene Stellen: `game/engine/{mover,npc,interpreter,scripts,boot}.rb`,
  `game/main.rb`, `game/engine/mapcheck.rb`, `src/editor/editor_main.cpp`,
  `tools/{move_route_test,script_test,mapcheck_test}.rb`.

### [CI/Build] Artefakt enthielt keine Laufzeit-Daten — erledigt (19f)
- Symptom (User-Konsole unter Downloads/Build): „Ruby-Fehler in
  game\editor\boot.rb: LoadError", „prefabs.json nicht gefunden",
  „Projekt nicht gefunden: dorf" - alle drei beim Start des Editors.
- Ursache: `Rune3D-Windows`-Artefakt lud nur EXEs/DLLs hoch; `find_root()`
  findet `game/` aber nur neben der EXE, eine Ebene höher oder im CWD.
- Fix: CI kopiert `game/` + `projekte/` nach `build/` und lädt beides mit
  hoch (Artefakt ist selbstlaufend, EXEs liegen neben den Daten). Zusätzlich
  melden Rune3D.exe und RuneEditor.exe beim Start einen klaren Hinweis,
  wenn unter der Wurzel kein `game/` liegt.
- Betroffene Stellen: `.github/workflows/ci.yml`, `src/main.cpp`,
  `src/editor/editor_main.cpp`.
- Gefunden in: User-Konsolenausgabe (Download des 19e-Artefakts).

### [Engine/Launcher] RGSS-Schicht + Ersteinrichtung ohne Projekt — erledigt (19e)
- Wunsch (User): die Engine soll wie RPG Maker XP per RGSS in Ruby nutzbar
  sein, damit Spieler später im Script-Editor eigenen Custom-Code schreiben;
  ausserdem: gibt es kein Projekt, muss der Spieler eines erstellen können.
- Umsetzung: `game/engine/rgss.rb` legt die XP-API über die Engine
  (`$game_system/$game_switches/$game_variables/$game_self_switches/
  $game_party/$game_player/$game_map/$game_screen`, `Graphics`, `Input`,
  `Audio`, `load_data/save_data`); `RGSS.setup` läuft aus `Game.setup`.
  Launcher: ohne Projekte führt ein Willkommensbildschirm (:first) in die
  Projekterstellung (Enter/N = Name tippen, D = Demo-Dorf, Esc = beenden);
  `Project.ensure_demo` wird nicht mehr automatisch beim Start aufgerufen.
  `$game_system.menu_disabled/save_disabled` werden von Menü (Esc) und
  `Game.save_game` beachtet. Context-Helfer `fade`/`self_switch` ergänzt.
- Offene Reste: eigener Offen-Eintrag „RGSS-Schicht deckt noch nicht alles ab".
- Betroffene Stellen: `game/engine/{rgss,launcher,scripts,fade,boot}.rb`,
  `game/main.rb`, `tools/{rgss_test,script_test}.rb`.

### [Engine/Editor] Self-Switches + Bildschirmblende (XP-Features) — erledigt (19d)
- Wunsch: RPG-Maker-XP-Funktionen ergänzen (User-Vorgabe nach Etappe 19c).
- Umsetzung: Self-Switches A-D pro Event (`GameState`, Seiten-Bedingung
  `self_switch`, Interpreter-Befehle `self_switch`/`if_self_switch`,
  Savegame-Mitnahme, Editor-Formular und Self-Switch-Combos im Seite-Kasten)
  sowie Bildschirmblende (`game/engine/fade.rb`, Interpreter-Befehl `fade`,
  Vollbild-Alpha über die UI-Schicht, Reset bei Kartenwechsel).
- Betroffene Stellen: `game/engine/{state,event,interpreter,mapcheck,fade}.rb`,
  `game/main.rb`, `game/engine/boot.rb`, `src/editor/editor_main.cpp`,
  `tools/{self_switch_test,fade_test,mapcheck_test}.rb`.
- Folge-Etappen: weitere XP-Features (Bewegungsrouten, Zahleneingabe,
  Kampf-System …).

### [Editor] Objektliste zeigt nur einzeilige Kurztexte — erledigt (19c)
- Behoben mit dem ListView-Umbau in Etappe 19c: sechs Spalten (Objekt, X, Z,
  Drehung, Material) statt einzeiliger ListBox-Kurztexte.
- Ursprünglich gefunden in: Etappe 18i (Screenshot-Review).

### [Editor] Objektliste + Platzier-Vorschau — erledigt (19c)
- Symptom/Wunsch: einzeilige ListBox, Sofort-Einfügen ohne Vorschau; User wollte
  Listen-Auswahl, Geist-Vorschau am Cursor und Klick als Bestätigung.
- Fix: Objektliste als ListView mit sechs Spalten und Sortierung per Kopflick;
  Geist-Vorschau (eingefärbt, Raster- und drehungsgenau, `R` dreht in 15°);
  linke Spalte als drei Gruppen mit Radio-Modi; Kontextmenü für Viewport und
  Liste; `log/editor_objects.json` als Leseweg für Live-Tests.
- Betroffene Stellen: `src/editor/editor_main.cpp`, `tools/edclick.psm1`.
- Gefunden in: User-Rückmeldung nach Etappe 18k/18l.

### [Editor/Daten] Ersatzschreibung (ue/ae/oe) in Prosa + ANSI-Textaufrufe — erledigt (19b)
- Symptom: Prefab-Liste „Huette"/„Wegstueck", NPC „Waechter Mara", Dialogzeilen
  („… traegt der Weg …"), Launcher-Hilfe „Waehlen/Loeschen"; zugleich hätten
  echte Umlaute in Daten über die ANSI-Aufrufe (`SendMessageA` u. a.) als
  „HÃ¼tte" enden können.
- Fix: Prosa repo-weit auf echte Umlaute (maskiert: nur Kommentare/Strings/
  Doku-Fließtext, Identifier bleiben ASCII), JSON-Displaywerte surgical,
  24 Win32-Textaufrufe auf W-Varianten umgestellt, `build.ps1` mit UTF-8-BOM.
- Betroffene Stellen: 113 Dateien; Textpfad jetzt durchgängig UTF-8 → Wide.
- Gefunden in: User-Rückmeldung mit Editor-Screenshot (nach Etappe 19a).

### [Engine] `json_write` beschnitt Kommazahlen (`%.12g`) — erledigt (19a)
- Symptom: Beim Speichern im Editor wurden Zahlen still verkürzt:
  `yaw 3.141592653589793` → `3.14159265359`, Spielstandskoordinaten
  `2.0040341041749343e-05` → `2.00403410417e-05`. Kartenbreite `240.0` wäre als
  `2.4e+02` geschrieben worden, obwohl der Kommentar „wie Ruby
  JSON.pretty_generate" versprach.
- Fix: `write_number` sucht die kürzeste Präzision 1..17 mit `strtod`-Gegenprobe,
  schreibt Festkomma bei Exponent `[-4, 16)` (Ruby/Python-Verhalten), bildet
  `NaN`/`Unendlich` auf `null` ab (Datei bleibt lesbar, MapCheck meldet es) und
  stürzt bei Ganzzahlen außerhalb `long long` nicht mehr ab. Alle 13 JSON-Dateien
  des Repos sind damit bytegleich zu Rubys Ausgabe — geprüft von
  `tools/json_bridge_check.rb --strict-format` in CI, Belege in
  `tools/json_test.cpp` (88 Checks).
- Gefunden in: Etappe 19a (durch die neue Brückenprüfung).

### [Werkzeuge] `build.ps1 -Test` übergab Argumente mit Komma an g++ — erledigt (19a)
- Symptom: `ld.exe: cannot find '-std=c++20',` — der Linker suchte Dateien mit
  Komma im Namen.
- Ursache: Im Argument-Modus von PowerShell ist ein Komma kein Trenner, sondern
  bleibt am Token kleben. `& $Gcc '-a', '-b'` übergibt `"-a,"` und `"-b"`.
- Fix: Argumentlisten als Array bauen und mit `@` splatten (`$JsonTestFlags`,
  `$SuiteArgs`, `$BrueckeArgs`), wie `Build-Target` es mit `@CxxFlags`/`@Libs`
  schon immer tat.
- Gefunden in: Etappe 19a (erster CI-Lauf, Windows-Job).

### [Werkzeuge] Testliste stand nur als Fließtext im Handoff — erledigt (19a)
- Symptom: 16 Testnamen in einem Shell-Befehl im Handoff; jeder neue Test musste
  von Hand eingetragen werden, `tex_import_test.rb` kippte ohne gebaute EXE mit
  `raise` um.
- Fix: `tools/test_all.rb` findet Tests per Glob, kennt Voraussetzungen, meldet
  Übersprungene und liefert einen Exit-Code; in CI und über `build.ps1 -Test`.
- Gefunden in: Etappe 19a.

### [Doku] Gemischte Zeilenenden (12 Dateien CRLF, Rest LF) — erledigt (19a)
- Symptom: `.gitattributes` stand auf `* -text`, deshalb entschied der letzte
  Editor über CRLF/LF. Der Editor schreibt JSON mit LF — jede CRLF-Karte kippte
  beim Speichern komplett um (Diff-Flut, kein Review möglich).
- Fix: `.gitattributes` jetzt `* text=auto eol=lf`, CRLF nur für
  `*.ps1`/`*.psm1`/`*.manifest`; 20 Dateien umgestellt; `tools/lint_repo.rb`
  bewacht die Konvention in CI.
- Gefunden in: Etappe 19a.

### [Doku] Repo ohne README — erledigt (19a)
- Symptom: Kein Einstieg für neue Rechner/Mitwirkende; Bau- und Testbefehle
  standen nur im Handoff (mit festem Pfad `C:/Users/jusagu/Desktop/Engine`).
- Fix: `README.md` mit Zweck, RPG-Maker-XP-Vergleich (was da ist/was fehlt),
  Voraussetzungen, Bauen, Testen, CI-Jobs, Projektstruktur, Bedienung,
  Datenformat.
- Gefunden in: Etappe 19a.

### [Werkzeuge] `build.ps1` lief nur auf einem Rechner — erledigt (19a)
- Symptom: `$RubyRoot = 'C:\Ruby34-x64'`, `include\ruby-3.4.0` und
  `-lx64-ucrt-ruby340` waren hart kodiert — auf jedem anderen Rechner und in CI
  brach das Skript mit „Fehlt: …" ab.
- Fix: Suche über `-RubyRoot` / `RUNE_RUBY_ROOT` / `ruby.exe` im PATH
  (`RbConfig::CONFIG['prefix']`) / bekannte Pfade; Header, `libdir`,
  `LIBRUBYARG_SHARED` und `RUBY_SO_NAME` aus `RbConfig`, mit
  RubyInstaller-3.4-Rückfall. Neu: `-Test`. Belegt durch den Windows-Job der CI
  (Ruby unter `C:\hostedtoolcache\windows\Ruby\3.4.x\x64`, DevKit-Toolchain
  darunter in `msys64\ucrt64`, GCC 16.2, beide EXEs warnungsfrei gebaut).
- Gefunden in: Etappe 19a.

### [Engine] Spieler konnte die Karte verlassen — erledigt (Etappe 18l)
- Symptom: Physik ließ den Spieler über den Kartenrand ins Leere laufen.
- Fix: `Physics::update` klemmt die Spielerposition auf
  ±(Kartenbreite/2 − Radius) × ±(Kartenhöhe/2 − Radius);
  Terrain-Bau erfolgt seit 18l pro Kartenwechsel (`enter_map → build_terrain`),
  damit die Grenzen der geladenen Karte gelten.
- Gefunden in: User-Rückmeldung („grenze der Map kann man nicht verlassen“).


### [Editor] Abgeschnittene Undo/Redo-Buttons + Leerraum/Verschobene Spalten beim Resize — erledigt (18i)
- Symptom: Bei 1024×640 liefen Undo/Redo in die Statusleiste, Labels waren in 96-px-Buttons abgeschnitten; bei großen Fenstern blieb unten viel Leerraum, Spalten zu schmal.
- Ursache: `layout_children()` nutzte feste y-Koordinaten (`tb_h + 358 … tb_h + 538`) und feste Spaltenbreiten (214/258).
- Fix: Spaltenbreiten `clamp(W*16/100,214,280)` / `clamp(W*19/100,258,340)`, Werkzeugliste nimmt freien Platz, Bedienblock folgt darunter (246 px), Undo/Redo volle Breite, Statusleisten-Felder proportional.
- Behoben in: Etappe 18i.

### [Editor] Fenster-Icon-Crash (0xc0000005 in der Titelzeichnung) — erledigt (18a)
- Ursache: `CreateIconIndirect` braucht ECHT monochrome Maske (`CreateBitmap` 1bpp) + 32bpp-DIB mit Alpha=255; Farb-Bitmap als Maske ist undefiniert.
- Behoben in: Etappe 18a.

### [Engine] Editor startete ohne Ruby-PATH nicht (0xc0150002 / LoadError json) — erledigt (18e+)
- Historisch 18e+: DLLs und `ruby_builtin_dlls\` wurden kopiert, winpthread statisch gelinkt und `RUBYLIB` fest gesetzt. Die verbleibende Stdlib-Lücke wurde in 19x gesondert bearbeitet.
- Behoben in: Etappe 18e+.

### [Engine] Splat-UVs schlug fehl, weil JSON.parse String-Schlüssel liefert — erledigt (18d)
- Ursache: `Rune::Gfx.terrain_splats` nimmt jetzt String- UND Symbol-Schlüssel.
- Behoben in: Etappe 18d.

### [Engine] Mal-Werkzeug radierte nicht im Live-Test — erledigt (18e)
- Ursache: MK_SHIFT = 0x4 (nicht 0x8 — 0x8 ist Strg).
- Behoben in: Etappe 18e.

### [Engine] Startzeit: prozedurale Klänge/Texturen rechnet Ruby — offen (Ausbau, Etappe B-Start)

- Symptom: Der Kaltstart bis zum Titel dauerte ~2,7 s (ruby.wasm, gleiche
  Attrappen). Profil: `Sounds.register_all` ~1 000 ms (`musik` allein ~500 ms
  für 8 s bei 11 025 Hz), `Textures.register_all` ~250 ms - nicht das Laden
  der Daten (`scripts.json` 550 KB: ~7 ms).
- Stand: sampleweise Schleifen auf `while`/lokale Variablen umgestellt, Musik
  blockweise je Akkord, Zeilenpuffer für Texturen, Merker je Prozess
  (`@registered`/`@built`). Kaltstart ~1,6 s, Titel erneut ~18 ms statt
  ~230 ms; alles byte-identisch (`tools/texture_gen_test.rb`). Siehe ROADMAP
  „Startzeit“.
- Offen: die Synthese ganz nach C++ ziehen (Sinus/Tiefpass/Puffer in
  `src/core`, Ruby reicht nur Parameter) - dann fällt der Rest weg. Ebenso
  prüfen, ob die Sounds überhaupt vor dem ersten `play` gebraucht werden
  (lazy beim ersten Titel/Spielstart).
- Betroffene Stellen: `game/engine/sounds.rb`, `game/engine/textures.rb`,
  `game/editor/boot.rb`, `tools/sound_test.rb`, `tools/texture_gen_test.rb`.

### [Editor] Karten-Optik „look": noch kein Formularfeld — offen (Ausbau, Etappe B-Optik)

- Was: Der `look`-Block einer Karte (Bloom/Vignette/Farbe/AO/SMAA/Tiefe,
  Presets in `game/engine/map_look.rb`) wirkt im Spiel, ist im Menü
  abschaltbar und überlebt Editor-Speichern - aber F2 hat dafür noch keine
  Bedienung. Kartenautorinnen müssen den Block derzeit von Hand in die
  Kartendatei schreiben.
- Nächster Schritt: Reiter „Optik" in `src/editor/map_props_form.h` mit
  Preset-Auswahl + Reglern (Muster: Reiter „Himmel & Licht", Etappe 36);
  Vorschau über `terrain_preview.h`. Feldkatalog weiterhin NUR aus
  `MapLook::FELDER` ableiten, sonst entsteht ein zweiter Katalog.
- Kleiner Zusatz: Die Post-Kette läuft über ein HDR-Ziel; auf sehr alten
  GPUs/WARP kostet Bloom messbar Bildrate. `look_off` in `system.json` ist
  die Notbremse - ein Hinweis im Log wäre hilfreich, wenn die Bildrate
  dauerhaft unter ~30 fps liegt.
- Betroffene Stellen: `game/engine/map_look.rb`, `game/main.rb`
  (`apply_map_look`, Menüpunkt „Bild-Effekte"), `game/engine/mapcheck.rb`,
  `src/editor/map_props_form.h`, `tools/map_look_test.rb`,
  `tools/sync_test.rb`, `tools/editor_workflow_test.cpp`.
