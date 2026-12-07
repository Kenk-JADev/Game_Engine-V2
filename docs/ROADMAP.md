# ROADMAP — Rune3D näher an RPG Maker XP bringen

**Zweck dieses Dokuments:** eine einzige, verbindliche Übersicht darüber,
**was sich verbessern lässt, was fehlt und was noch hinzugefügt wird**, damit

1. die Engine **genau wie RPG Maker XP über Ruby-Code (RGSS)** benutzbar wird
   (Teil A), und
2. der **Windows-Editor** als Werkzeug für die Spielentwicklung **deutlich
   einfacher und angenehmer** zu bedienen ist (Teil B).

Dieses Dokument ersetzt die verstreuten Etappen- und Handoff-Notizen. Es ist
nach vorn gerichtet: jeder Eintrag nennt den **Stand heute**, die **Lücke** und
den **Ausbau**. Die Priorität (Hoch / Mittel / Niedrig) sagt, was zuerst kommt.
Detailquellen bleiben `docs/XP_VERGLEICH.md` (Systemvergleich),
`docs/XP_RECHERCHE.md` / `docs/XP_EDITOR_RECHERCHE.md` (XP-Originalverhalten),
`docs/STUFENPLAN_EDITOR_UND_XP_SCRIPTS.md` (RGSS-Stufen S1–S8) und
`docs/architecture.md`.

**Statussymbole:** ✅ vorhanden · ⚠️ teilweise / anders · ❌ fehlt.

**Grundstand heute:** 104 Event-Befehle in 11 Bereichen, alle an die Engine
angebunden; F9 pflegt alle 13 XP-Datenbankregister; RGSS-Schicht für
`$game_*`/`$data_*`/`Graphics`/`Input`/`Audio` vorhanden; XP-Defaultscripts als
Manifest analysiert, aber **noch nicht als Spielablauf lauffähig**. Der Editor
hat Hauptfenster, Kartenbaum, 3D-Viewport, F2–F11-Dialoge, Undo/Redo und
Playtest mit Sperre.

**Zielarchitektur (siehe A0):** Das Ingame-System läuft **nur über Scriptcode
im Script-Editor** — die **RGSS-Defaultscripts mit wenigen 3D-Umschreibungen**,
kein vorinstallierter Eigencode. **C++** stellt das 3D-Backend (Charaktere,
Modelle, Terrain, Rendering, Physik) und die RGSS-Laufzeit bereit.

---

# Teil A — Engine „genau wie RPG Maker XP" in Ruby (RGSS)

**Zielarchitektur (verbindlich):** Das Ingame-System läuft **ausschließlich über
Scriptcode im Script-Editor (F11)** — und zwar über die **RGSS-Defaultscripts**
(`XP-Defaultscript/`, 000–089) mit **wenigen Umschreibungen für 3D**. Es gibt
**keinen vorinstallierten Eigencode**, der die Spiellogik ersetzt: Die
`Game_*`-, `Interpreter`-, `Scene_*`-, `Window_*`-, `Spriteset_*`-Klassen sind
die editierbaren Defaultscripts — genau wie in RPG Maker XP.

**C++ liefert das 3D-Backend und die RGSS-Laufzeit:** Charaktere, Modelle,
Terrain, Kamera, Physik, Rendering, Wetter, Partikel, Audio, Input sowie die
RGSS-Primitive (`Graphics`/`Input`/`Audio`, `Bitmap`/`Sprite`/`Window`/
`Viewport`, `Font`/`Color`/`Tone`/`Rect`/`Table`). Die Ruby-Scripts rufen diese
C++-API auf; die **gesamte Spiellogik bleibt im Script-Editor änderbar**.

## A0. Zielarchitektur: Defaultscripts als System, C++ als 3D-Backend

| Schicht | Zuständigkeit | Heute | Ziel |
|---|---|---|---|
| **C++ (nativ)** | 3D: Charaktere/Modelle, Terrain, Kamera, Physik, Rendering, Wetter, Partikel; RGSS-Laufzeit: Graphics/Input/Audio, Bitmap/Sprite/Window/Viewport, Font/Color/Tone/Rect/Table | Renderer + Ruby-VM vorhanden; RGSS-Primitive teils Ruby-Rümpfe | RGSS-Primitive als echte C++-Bindung; 3D-Charakter-/Modell-API für Scripts |
| **Ruby-Scripts (F11)** | das gesamte Spielsystem: `Game_*` / `Interpreter` / `Scene_*` / `Window_*` / `Spriteset_*` / `Sprite_*` — die XP-Defaultscripts, für 3D umgeschrieben | Spiel läuft über vorinstallierte Engine-Module (`game/engine/*.rb`); Defaults nur im Namensraum `XP` analysiert | Defaultscripts sind die echte Spiellogik; Engine-Module werden zur dünnen 3D-Anbindung oder ersetzt |
| **Daten** | Karten/Events/Datenbank als JSON (statt Marshal), von den Scripts gelesen | ✅ JSON | `RPG::*`-Adapter liest JSON; Scripts nutzen `$data_*` wie XP |

**Konsequenz:** Die heutigen Engine-Module (`battle.rb`, `party.rb`,
`interpreter.rb`, `scene_*.rb`, `event.rb`, `npc.rb`, …) sind ein
**Übergangsgerüst**. Ziel ist, dass die gleichnamigen XP-Defaultscripts
(`Game_Party`, `Game_Battler`, `Interpreter 1–7`, `Scene_Battle`, `Scene_Map`,
…) die Logik tragen — angepasst nur dort, wo 3D statt 2D-Kacheln nötig ist.
Was heute Ruby-Eigencode ist, wandert entweder in die **Defaultscripts**
(Spiellogik) oder in das **C++-Backend** (3D-/RGSS-Primitive). Ein XP-Nutzer
soll seine gewohnten RGSS-Skripte schreiben/ändern können und sie laufen.

**Die „paar Umschreibungen für 3D":**
- `Sprite_Character`/`Spriteset_Map` (Ruby) rufen eine **C++-3D-Charakter-API**
  (Modell/Billboard, Animation, Position) statt 2D-Bitmap-Blit.
- `Tilemap`/`Plane` → Adapter auf **3D-Terrain** bzw. Hintergrundebene (C++).
- `Game_Map`/`Game_Player`/`Game_Character` → 3D-Position/Passierbarkeit über
  die C++-Terrain-/Physik-API statt Kachelraster.
- `Scene_Battle` → 3D-Kampfumgebung (C++) + RGSS-Fenster; `Graphics.freeze/
  transition` als echte C++-Überblendung.
- `089 - Main` startet das Spiel als frame-sicherer Fiber im Engine-Takt.

Die Abschnitte A1–A9 beschreiben, **was die Defaultscripts vom C++-Backend und
von den Daten brauchen**, um bis auf diese 3D-Umschreibungen unverändert zu
laufen. Bewusste 3D-Abweichungen stehen in A10.

**✅ B3D — 3D-Runtime in Ruby gestärkt:** Über die unmittelbare Native-API
hinaus ist der Ruby-Szenengraph jetzt ein echtes 3D-Werkzeug. `game/engine/
vec3.rb` (`Vec3`) liefert wiederverwendbare 3D-Mathematik in Engine-Konvention
(Vektoren, Rotationen `Rx*Ry*Rz`, Matrizen, Euler-Zerlegung, Komposition).
`Node` erbt Versatz/Drehung/Skalierung hierarchisch vom Elternknoten
(`world_transform`; identische Wurzel = unveränderte flache Karten-Szenen),
`Node.new(mesh: id)` zeichnet OBJ-Meshes statt Boxen, und `Pick.scene`/
`Scene#pick` treffen Nodes über Welt-Transformationen (mit `Rune::Camera.ray`
für Maus-Picking). **Aus dem Script-Editor (F11) nutzbar:** der öffentliche
Zugriff `Game.scene` lässt Projekt-Skripte (Namensraum `XP`) Nodes in die
laufende Welt hängen (`Game.scene.add(Node.new(...))`), `Node#remove` hängt sie
wieder aus, und `Pick.closest` trifft verschachtelte Nodes in Weltmaß. Kopflos
geprüft (`tools/vec3_test.rb`, `tools/node3d_test.rb`, `tools/menu_test.rb`);
Details und Beispiel in `docs/architecture.md` („3D aus dem Script-Editor").

**✅ B-XP — UI-Deferral an die XP-Defaultscripts (Mechanik):** Damit das XP-System
greift (UI aus dem Script-Editor statt fest in `main.rb`), erkennt die Engine
jetzt XP-Szenen als UI-Besitzer: `Game.xp_ui_active?`/`xp_menu_scene?`/
`xp_map_scene?`. `menu_szene?` hält die Welt an, wenn eine XP-UI-Szene steht;
das eingebaute Esc-Menü öffnet nur noch ohne treibende `XP::Scene_Map` (die
XP-Scene_Map öffnet das Menü selbst). Der Titel zeichnet XP-Fenster über
`Graphics.draw`. Fallback (Engine-Szenen/Esc-Menü) bleibt garantiert, auch wenn
der XP-Fiber stirbt. **Custom-Code geschützt:** Erkennung über die Vererbungs-
kette (`is_a?`/`ancestors`), damit Entwickler-Unterklassen/Reopens von XP-Szenen
deferralisieren; Ladereihenfolge Defaults vor eigenen Skripten. Kopflos geprüft
(`tools/xp_ui_test.rb`, 18 Checks).
**✅ S7/S8 — Default-Karte XP-getrieben, Kampf verzahnt:** `ensure_main_scene!`
setzt jetzt `XP::Scene_Map` (`neue_karten_szene`). Die Klassenwahl hängt an
`xp_szene_quelle?` (Szenen geladen + 089), nicht am lebenden Fiber — der
Kaltstart baut die Karte vor `start_main`. Die Karte hält über den
XP-Mechanismus selbst an (`break if $scene != self`): `Game.battle_start`
wechselt auf `XP::Scene_Battle`, dessen `main` (`XPBattleBridge`) nur den
Szenen-Lebenszyklus besitzt — simuliert/zeichnet wird der 3D-Kampf einmal in
der Engine, danach `battle_proc` (XP 0/1/2) und zurück auf die Karte. Ein
Karten-Interpreter (`map_interpreter` = `Game.interpreter`, XP-Aufruf ohne dt
pro Frame idempotent). `Game_Map` bekommt XP-Blank-Werte bei der Erzeugung
statt Leser-Overrides; `RPG::Cache` baut nach `dispose` neu auf. Fallbacks:
ohne XP-Quelle und bei totem Fiber (`xp_szene_fallback!`) die Engine-Karte.
Dazu die XP-Lese-API für Figuren (`FigureSprite`) und Helden (`XPActor`,
eine Quelle, Kampfwerte über Combat) — ohne sie liefen Spriteset_Map und
Scene_Menu in NoMethodError. Geprüft: `tools/xp_battle_test.rb` (29 Checks, inzwischen 35),
Helden-Vertrag über alle 90 Defaults, und `encounter_test` fährt die
XP-Quelle auf **CRuby/CI grün** (Default-Karte XP, kein Skriptfehler, Esc
ohne Doppelmenü, Begegnung → Kampfszene, ein Interpreter).
**Offen:** Windows-Sichtprüfung der Renderung (2D-Sprites/Fenster über der
3D-Welt, Kampfübergang). Details: `docs/architecture.md`
(„Default-Karte und Kampf: wer verarbeitet was").

**Nachtrag — Defaults im Projekt und Laden/Namenseingabe über XP:** Alle 90
Defaults stehen in der Projekt-`scripts.json` (Vorlage + Demo, 92 Einträge);
`XPScriptsImport.merge` ergänzt nur fehlende und lässt überschriebene
Defaults bytegleich (Custom-Code). `XPBoot` besitzt das Laden —
`Scripts.run_startup` evaluiert keine Defaults mehr, denn der zweite
Durchlauf überschrieb die installierten Brücken (`XP::Scene_Battle#main`)
und erzeugte doppelte `XP::Game_*`-Klassen. Laden/Namenseingabe laufen jetzt
den XP-Weg: `Game_Temp` → `Scene_Map#call_shop/call_name` →
`XP::Scene_Shop`/`XP::Scene_Name` (`XPDialogBridge`), Warten am Ruf-Flag,
Rückkehr zur Karte; ohne XP-Quelle bleibt der Engine-Weg. Geprüft:
`xp_default_owner_test` (11), `xp_dialog_test` (27), `xp_scripts_test`,
`xp_battle_test` (+6), `runtime_boot_test` (gepacktes Spiel).

## A1. Datenmodell `$data_*` und `RPG::*` — Priorität: Hoch — ✅ umgesetzt

**Stand:** Das kanonische RGSS1-Datenmodell ist vorhanden
(`game/engine/rgss_data.rb`): `RPG::Actor/Class/Item/Skill/Weapon/Armor/Enemy/
Troop/State/Animation/Tileset/CommonEvent/Event/System` mit allen XP-Standard-
werten und Unterobjekten (`Class::Learning`, `Troop::Member/Page`,
`Enemy::Action`, `System::Words`, `Event::Page`, `MoveRoute/MoveCommand`,
`AudioFile`). Dazu die Werttypen `Table` (Parameter-/Element-/State-Ranks) und
`Color`.

`load_data_globals` (`rgss.rb`) baut daraus **XP-Arrays mit Integer-Index**
(Index 0 = `nil`): `$data_actors[1]` ist ein `RPG::Actor`, `$data_system` ein
`RPG::System`. Der Adapter `RPG.from_database` übersetzt die Rune3D-Datenbank
(JSON, String-IDs) **verlustfrei** in XP-Felder und löst Querverweise
(Skill-/State-/Gegner-/Klassen-Namen) über eine Name↔Index-Brücke
(`RGSS.data_id`). Fehlende Heldenklassen werden nur in der XP-Sicht ergänzt.

| Bereich | Stand |
|---|---|
| `$data_actors/classes/items/skills/states/weapons/armors/enemies/troops` | ✅ XP-Array, `RPG::*`-Objekte |
| `$data_animations/$data_tilesets/$data_common_events` | ✅ XP-Array (Daten in `database.json`) |
| `$data_system` | ✅ `RPG::System` (Startparty, Words, SE, Schalter/Variablen) |
| `RPG::*`-Datenklassen + `Table`/`Color` | ✅ kanonische XP-Standardwerte |
| Name↔Index-Brücke | ✅ `RGSS.data_id(:skills, 'kraftschlag') #=> 1` |

**Nachweis:** `tools/rgss_data_test.rb` (38 Prüfungen) baut u. a. mit den
**echten Defaultscripts** `Game_Battler`/`Game_Actor` einen Helden aus `$data_*`
auf (maxhp, gelernte Fertigkeiten). `rgss_test`/`graphics_test` sind auf das
XP-Array-Modell umgestellt.

**Bewusst offen (Folgestufen):** exakte Level-/EXP-Kurven und Kampf-Feinheiten
(A5/A6), Befehlslisten der Common Events als `RPG::EventCommand` (A8),
Spielwirkung von Animationen/Tilesets (A6/B7), Anbindung der System-SE/BGM an
die Szenen (A3/A8).

**Dateien:** `game/engine/rgss_data.rb` (neu), `game/engine/rgss.rb`
(`load_data_globals`), `game/engine/boot.rb`, `game/data/database.json`
(+ `system`/`animations`/`tilesets`, synchron in `projekte/dorf`).

## A2. Spielobjekte `$game_*` — Priorität: Mittel — ✅ umgesetzt

| Bereich | Stand |
|---|---|
| `$game_system/switches/variables/self_switches` | ✅ live gekoppelt |
| `$game_party` | ✅ `actors`/`steps`/`item_number`, dazu `weapons`/`armors` (Hash), `weapon_number`/`armor_number` mit `include_equipment:`, `gain_weapon`/`lose_weapon`/`gain_armor`/`lose_armor`; `Party.equipment_count` zählt beide Rüstungsplätze |
| `$game_player` | ✅ `moving?` echt (Route oder Strecke seit `update`), `screen_x`/`screen_y` über `Characters`, `terrain_tag` = Bodenhöhe; `center` bleibt No-Op (Kamera folgt in 3D automatisch) |
| `$game_map` | ✅ `passable?(x,z,d)` über Kartengrenze + `Passage`, `tile_id` = 0 und `terrain_tag` = Bodenhöhe (3D statt Kacheln), `events` als ID-Hash; `setup` bleibt der XP-Adapter (`RPG.map_from_json`) |
| `$game_screen` | ✅ `start_flash`/`start_shake` wirken über `ScreenFx` (echtes RGB), `pictures[n]` über das Bild-Backend (`RGSS::GamePicture` bzw. gebrücktes `::Game_Picture`) |
| `$game_temp` | ✅ `message_text` als Warteschlange, `TempActions.tick` spielt sie über `:message` ins Nachrichtenfenster |
| `$game_troop`/`$game_battle` | ✅ lesen den laufenden Kampf live aus `Battle` (Gegner, Runden, Ergebnis, `can_escape?`/`can_lose?`); ohne Rune3D-Kampf bleibt die XP-eigene Truppenliste |

**Bewusst offen:** `Graphics.play_movie` braucht einen Video-Decoder (A4),
ein echtes Ton-Mapping für `screen_tone` einen Shader (B-Stufen).

**Dateien:** `game/engine/rgss.rb`, `game/engine/xp_boot.rb` (Brücken für
`passable?`/Bilder/Truppe), `game/engine/party.rb`, `game/engine/screen_fx.rb`,
`game/engine/temp_actions.rb`, `game/engine/event_runtime.rb`
(`battle_bgm`/`battle_end_me` als `RPG::AudioFile`-Hash), `game/main.rb`,
`tools/rgss_test.rb`.

## A3. RGSS-Grafik: Bitmap/Sprite/Window/Viewport & Hilfsklassen — Priorität: Hoch — ✅ umgesetzt

**Stand:** Die RGSS-Grafikklassen in `game/engine/graphics.rb` sind keine
Rümpfe mehr, sondern arbeiten mit echten RGBA-Pixeln. `Bitmap` hält einen
CPU-Puffer (`Bitmap.new(w,h)` oder `Bitmap.new("datei")` über den vorhandenen
`image_loader`), `Sprite`/`Window`/`Plane` reichen ihn als Textur an die
C++-Bildbindung `Rune::Gfx.image`/`.picture` durch. Die Pixelarbeit (Blit,
Text, Füllen) bleibt in Ruby und ist damit kopflos testbar; das Hochladen der
Textur und die Darstellung laufen über die bestehende D3D11-Bindung.

| Klasse | Stand |
|---|---|
| `Bitmap` | ✅ `new(w,h)`/`new(datei)`, `blt`, `stretch_blt`, `fill_rect`, `clear_rect`, `clear`, `draw_text`, `text_size`, `get_pixel`/`set_pixel`, `hue_change`, `font`, `rect`, `dispose` |
| `Sprite` | ✅ Bitmap + `src_rect`, `tone`, `color`, `flash`, `bush_depth`, `mirror`, `zoom`, `angle`, `opacity` (0..255), `blend_type`, `visible` |
| `Window` | ✅ `contents`-Bitmap, `windowskin`, `openness`/`open?`/`close?`, `pause`, `active`, `cursor_rect`, Cursor-Blinken |
| `Window_Base`/`Window_Selectable` | ✅ XP-Hierarchie (`Window_Base < Window`, `Window_Selectable < Window_Base`), `item_max`/`column_max`/`row_max`/`top_row`/`oy`, Cursor-Rechteck |
| `Viewport` | ✅ `rect`, `z`, `color`, `tone`, `visible`, Vererbung an Kinder |
| `Font` | ✅ `name/size/bold/italic/color`, `Font.default_*`, eingebaute Pixelschrift (`rgss_font.rb`) für `draw_text`/`text_size` |
| `Color`/`Tone`/`Rect`/`Table` | ✅ `Color`/`Table` aus A1, `Tone`/`Rect` mit RGSS-Vertrag (`set`, `empty`, `to_s`) |
| `Plane`/`Tilemap` | ✅ `Plane` als scrollende Bildebene; `Tilemap` mit `tileset`/`map_data`/`ox`/`oy` (3D-Terrain-Zuordnung folgt A10) |
| `RPG::Cache`/`RPG::Sprite`/`RPG::Weather` | ✅ Cache lädt Bitmaps (tile/character/battler/icon/windowskin/…), `RPG::Sprite` mit Effekten, Weather über `::Weather` |

**Nachweis:** `tools/rgss_graphics_test.rb` (52 Prüfungen) prüft den RGSS-Vertrag
und **evaluiert die echten Defaultscripts** `Window_Base` (029),
`Window_Selectable` (030), `Window_Command` (031), `Window_Help` (032),
`Sprite_Character`/`Sprite_Battler` (023/024) und `Sprite_Timer` (026) auf der
Laufzeit. `tools/graphics_test.rb` ist auf den echten Vertrag umgestellt
(RGBA-Pixel, `src_rect`, `openness`, `item_max`/`top_row`/`oy`).

**Bewusst offen (Folgestufen):** gemischte z-Ordnung zwischen RGSS-Sprites und
direkten `Rune::Gfx`-Aufrufen (C++-Overlay zeichnet Bilder → Rechtecke → Text;
Queue-Umbau in `src/gfx/ui.cpp`), echte Windowskin-Grafik statt Farbfläche,
Systemschriften/Projekt-`Fonts/` statt eingebauter Pixelschrift (B-Stufen),
Tilemap→3D-Terrain (A10).

**Dateien:** `game/engine/graphics.rb` (Neuschreibung), `game/engine/rgss_font.rb`
(neu), `game/engine/boot.rb`, `game/engine/image_loader.rb` (absolute Pfade),
`tools/rgss_graphics_test.rb` (neu), `tools/graphics_test.rb`.
**Meilenstein S4/S7** aus dem Stufenplan.

## A4. `Graphics` / `Input` / `Audio` — Priorität: Mittel — ✅ umgesetzt

| Modul | Stand |
|---|---|
| `Graphics` | ✅ frame_rate/count, fadeout/fadein, brightness, freeze/transition (S5); `width`/`height` = echte Fenstergröße (ohne Fenster 640×480); `play_movie` warnt + meldet ins Backlog und gibt `false` (kein Video-Backend) |
| `Input` | ✅ Konstanten, trigger?/press?/dir4/dir8; `update` zählt die Haltedauer, `repeat?` feuert nach 20 Frames im 6er-Takt (ohne `update` weiter wie `trigger?`) |
| `Audio` | ✅ Datei (WAV/OGG/MP3), Pitch, fade, memorize/restore; `bgm_pos`/`bgs_pos`/`se_pos`/`me_pos` + `bgm_laenge` über die neue Bindung `Rune::Sound.position`/`length` |

**Bewusst offen:** Video-Wiedergabe (`play_movie`) und MIDI-Positionen - der
Mixer spielt PCM, ein Decoder fehlt (Backlog).

**Dateien:** `game/engine/rgss.rb` (Graphics/Input/Audio),
`game/engine/audio_files.rb` (`position`/`laenge`/`klangname`),
`src/core/sound.{h,cpp}` (`position_of`/`length_of`), `src/ruby/vm.cpp`
(`Rune::Sound.position`/`length`), `tools/rgss_test.rb`.

## A5. Szenen & Menü — Priorität: Hoch

XP hat 16 Szenen. Rune3D hat Title/File/Map/Gameover und seit diesem Schritt
auch Item/Skill/Equip/Status/Menu/Shop/Name/End/Debug als eigene Klassen.
Offen bleibt der vollständige Kampf (`Scene_Battle`, siehe A6):

| Szene | Stand heute | Lücke | Ausbau |
|---|---|---|---|
| `Scene_Item` | ✅ eigenständige Szene | — | `Scene_Item < Scene_Selectable`: Gegenstandsliste → Zielwahl, Wirkung über `Party.use_item`; Esc steigt eine Ebene zurück |
| `Scene_Skill` | ✅ Fertigkeiten im Menü nutzbar | — | Held → Fertigkeit → Ziel; XP-`occasion` (0 nie/1 immer/2 Menü/3 Kampf) entscheidet, Heilung/Buff wirken über Party |
| `Scene_Equip` | ✅ Ausrüstung anlegen/wechseln | — | Held → Slot → Stück über `Party.change_equipment`; dasselbe Stück noch einmal wählen legt ab |
| `Scene_Status` | ✅ Detailwerte + EXP-Balken | Gesichter als Bilddateien (face_key wird gezeichnet, wenn vorhanden) | ATK/DEF/SPI/AGI mit Ausrüstung, Treffer/Ausweichen aus `Combat`, EXP-Balken, Zustände, Links/Rechts blättert |
| `Scene_Shop` | ✅ eigenständige Szene | — | Reiter Kaufen/Verkaufen über `Shop` (Preise/Gold/Bestand bleiben dort); Event-Befehl `shop` öffnet die Szene, `UI.shop` bleibt Fallback |
| `Scene_Name` | ✅ Zeichenraster mit Umlauten | — | XP-Zeichenraster (Ä/Ö/Ü/ß, Akzente, Ziffern) plus Löschen/Fertig/Abbruch; `NameInput` bekommt `unicode:` als Opt-in, der ASCII-Standard bleibt unverändert |
| `Scene_End` | ✅ Beenden-Dialog | — | Neues Spiel/Fortsetzen/Beenden wie am Titel, kurze Eingabesperre gegen Durchschlagen, Esc geht zum Titel |
| `Scene_Debug` | ✅ Schalter/Variablen/Items/Gold/Party | — | Register → Werte direkt verändern, alles über `GameState`/`Party`; im Schnellmenü nur im Debugmodus (F2) |
| `Scene_Battle` | ⚠️ Grundgerüst | siehe A6 |
| Menü-Gedächtnis | ✅ `@@menu_index` | — | `Scene_Menu.menu_index` merkt den Cursor; Schnellmenü (Esc) und `Scene_Menu` teilen sich den Speicher |

**Dateien:** `game/engine/scene_*.rb`, `game/main.rb` (`menu_items`),
`game/engine/ui.rb`, `game/engine/shop.rb`, `game/engine/name_input.rb`.

**A5-Teilschritt (Kern-Szenen):** Neue Basis `Scene_Selectable < Scene_Base`
liefert Listenführung (Cursor mit Umbruch), Bestätigen/Zurück, Einfrieren der
Welt und einen gemeinsamen Zeichenrahmen. Darauf stehen `Scene_Item`,
`Scene_Skill`, `Scene_Status`, `Scene_Equip` und `Scene_Menu` — alle als
Top-Level-Klassen, die Projekt-Skripte überschreiben oder über `$scene`
setzen dürfen. `main.rb` erkennt eine Menü-Szene über `Game.menu_szene?`,
hält die Simulation an, gibt ihr den Frame (vor der Esc-Menüprüfung, damit
Esc die Szene erreicht) und zeichnet sie über das eingefrorene Bild. Das
Schnellmenü behält seine Unterfenster und bekommt den Punkt **Ausrüstung**,
der `Scene_Equip` öffnet; `@@menu_index` wird mit `Scene_Menu` geteilt.
Tests: `tools/scenes_test.rb`.

**A5-Teilschritt (Laden, Name, Ende, Debug):** `Scene_Shop` und `Scene_Name`
ersetzen die modalen Fenster, sobald sie geladen sind — `Game.shop_modal?`
und `Game.name_modal?` sorgen dafür, dass Fenster und Szene nie dieselben
Tasten sehen. Der Interpreter öffnet bei `shop`/`name_input` die Szene und
blockiert weiter wie bisher (`Shop.active?`/`NameInput.active?`), damit
Event-Programme unverändert weiterlaufen. `Scene_Name` wählt Zeichen aus
einer Tabelle wie XP; dafür kann `NameInput` auf Wunsch Unicode
(`[[:alpha:][:digit:] ]`) statt ASCII prüfen. `Scene_End` bietet dieselben
drei Wege wie der Titel, `Scene_Debug` verändert Schalter, Variablen, Items,
Gold und Party über die echten Module — kein zweiter Wahrheitszustand.
Tests: `tools/scenes_test.rb` (Szenen) und `tools/menu_test.rb`
(Gate, Vorrang vor den Fenstern, Event-Befehle).

## A6. Kampf — Priorität: Hoch

| Merkmal | Stand heute | Lücke | Ausbau |
|---|---|---|---|
| Befehle je Held | ✅ Angriff/Fertigkeit/**Wache**/Item/Flucht | — | Wache halbiert Schaden bis zur nächsten eigenen Runde (`guarding?`, Reset am Rundenbeginn) |
| Skills | ✅ MP/Power/Art/Ziel + **Elemente/Erfolgsrate/Status-Plus-Minus** | — | `element_set` × `element_ranks` (A..F, E immun/F Absorption), `hit`-Erfolgsrate, Trefferprobe, `variance`, `plus/minus_state_set` |
| Zustände | ✅ poison/regen/Boni + Schlaf/Stille/Paralyse + **Rang/Folgewirkung** | — | `restriction`, Slip-Damage, `auto_release_prob`, `shock_release_prob`, `cant_evade`, `rating` (Hauptzustand), `state_ranks` (Immunität), `plus/minus_state_set` |
| Parameter | ✅ Basiswerte + **Ausrüstung wirkt** + XP-Ableitung | — | `Combat.parameter` leitet Str/Dex/Agi/Int → Atk/Pdef/Mdef/Hit/Eva ab; `ausruestung_boni` addiert Waffen-/Rüstungswerte auf das JSON-Modell |
| Gegner-KI | ✅ Aktionstabelle mit Bedingungen | — | `EnemyAI`: kind/basic/skill, Bedingungen always/turn/hp/level/switch (+state), Rangfenster und gewichtete Wahl wie XP `make_action` |
| Animationen | ✅ Animation1/Animation2 je Kämpfer | Echte Animationsframes (Billboard-Sheets) | `animation1_id` (Anwender) / `animation2_id` (Ziel) aus Fertigkeit, Waffe oder Gegner; 3D-Partikel an Kämpferposition |
| Battleback/BGM/ME | ✅ gekoppelt | — | `MapEffects.draw_battleback`, `musik_start` (battle_bgm) und `musik_ende` (battle_end_me bei Sieg) sind im Kampfablauf verdrahtet |
| Level-Up | ✅ Kurven aus `RPG::Actor#parameters` | F9-Reiter für die Kurvenpflege | Kurve setzt Werte je Stufe (XP-Table 6×100 oder benannte Listen), eigene `exp_list` je Held; ohne Kurve bleibt prozentuales Wachstum |

**Dateien:** `game/engine/battle.rb`, `game/engine/party.rb` (`level_up!`),
`game/engine/state.rb`, `game/data/database.json`.

**A6-Teilschritt (Wache + XP-Zustände):** `Battle::COMMANDS` führt jetzt
`Wache` (XP-Reihenfolge Angriff/Fertigkeit/Wache/Item/Flucht). `Battler#guard!`
halbiert eingehenden Schaden (Angriff wie Fertigkeit), Reset am Rundenbeginn.
`Battler#restriction` liest das XP-`restriction`-Feld, ersatzweise das neue
`Battle::RESTRICTION_KINDS`-Mapping (`sleep`/`paralyze` = 2 handlungsunfähig,
`silence` = 1 keine Fertigkeiten); Schlaf/Paralyse lassen Held **und** Gegner
aussetzen, Stille verweigert nur Fertigkeiten. `zustaende_ticken` wirkt jetzt
auch bei XP-`slip_damage` (10 % Max-HP, mind. 1) und `auto_release_prob`
(Heilchance pro Runde). Neue Datenbank-Zustände `schlaf`/`stille`/`paralyse`;
Editor-Katalog `database_state_kinds` und Demo-Datenbank nachgezogen. Tests:
`battle_state_test` (Guard/Restriction/Slip), `battle_test`/`skills_test`/
`encounter_test`/`sync_test` an die neue Befehlsreihenfolge bzw. den Katalog
angepasst. Offen: Gegner-Aktionstabelle, Animationen, Level-Up-Kurven.

**A6-Teilschritt (Kampfzahlen):** Neues Backend-Modul `game/engine/combat.rb`
trägt die XP-Rechenregeln: `ELEMENT_RANKS` A..F = 200/150/100/50/0/−100 %
(`elements_max_rate` nimmt den höchsten Satz), `STATE_RANKS` A..F =
100/80/60/40/20/0 %, Trefferprobe (`skill.hit` Erfolgsrate, dann `battler.hit`),
Ausweichen (`4 * eva`, nur körperlich, nicht bei `cant_evade`/Sperr-Zustand) und
Streuung (`variance`, XP-Amplitude). `Battler#hit/#eva/#main_state` und
`equip_boni` lesen Ausrüstung über `Party.equipment_def`; ohne Ausrüstung
bleiben alle Boni 0, das JSON-Modell bleibt also unverändert. Zustände bekommen
Folgewirkungen (`plus/minus_state_set`), Abschütteln bei Treffern
(`shock_release_prob`) und Rang (`rating`). Datenbank: `feuerball`/`eisspeer`
tragen `element_set`, Gegner `element_ranks`, Zustände `rating`; Schlaf ist
nicht ausweichbar und wird bei Treffern abgeschüttelt, Wut weckt aus Schlaf.
Tests: `combat_test` (58 Prüfungen) und `battle_a6_test` (Elemente, Immun/Absorption,
Treffer/Ausweichen, Ausrüstung, Zustandsfolgen).

**A6-Teilschritt (Gegner-KI, Level-Up, Animationen):** Neues Backend-Modul
`game/engine/enemy_ai.rb` liest die XP-Aktionstabelle (`RPG::Enemy::Action`):
`kind` basic/skill/transform, `basic` attack/guard/escape/nothing, Bedingungen
always/turn/hp/level/switch (Rune3D zusätzlich state) und `rating`. Wie XP
`make_action` wird das Rangfenster (max − 3) gewichtet gezogen; ohne `actions`
bleibt der einfache Angriff erhalten. `Battle.gegner_zug` führt die Aktion aus
(Fertigkeit auf Helden bzw. eigene Reihe, Verwandlung, Wache, Flucht).
**XP-Korrektur:** Die Parameterkurven liegen in `RPG::Actor#parameters`
(Table 6×100: maxhp/maxsp/str/dex/agi/int), **nicht** in `RPG::Class`.
`Party.level_up!` nutzt sie jetzt (`level_up_aus_kurve`, XP-Grundwerte werden
auf atk/def/spi/agi abgebildet), dazu eine eigene `exp_list` je Held über
`Party.exp_fuer`; ohne Kurve bleibt das prozentuale Wachstum. Animationen sind
über `animation1_id`/`animation2_id` (Fertigkeit → Waffe → Kämpfer) an
Kämpferpositionen gebunden; Battleback/BGM/ME waren bereits verdrahtet und sind
jetzt als ✅ geführt. Datenbank: `bandit`/`kristallwache` tragen Aktionstabellen,
Fertigkeiten Zielanimationen, Gegner Animations-IDs. Tests: `enemy_ai_test`,
`level_up_test` (Kurvenblock), `battle_a6_test` (KI im Kampf, Animationen).

## A7. Event-Befehle — Restlücken — Priorität: Mittel — ✅ umgesetzt

| Befehl | Stand | Wirkung |
|---|---|---|
| Verzweigung (111) | ✅ 13 von 13 Arten | **Character** liest `param` einer Figur (`x/y/screen_x/screen_y/direction/terrain_id`) und vergleicht mit `comparator`/`value` |
| Variable steuern (122) | ✅ 9 Quellen | const/variable/random/item/self + **actor/enemy/character/other**; `param` nennt den XP-Wert, `src` den Helden/Gegnerplatz/die Figur. `constant` (Katalogname) gilt als `const` |
| Event positionieren (202) | ✅ | eigener Befehl `set_event_location` (Register-Nr. 104) mit `target` player/this_event/event, `event_id`, `x`/`y` (Kartenebene, `z` gleichwertig), `direction`, `relative`; `move_player` versteht dieselben Felder |
| ConditionalBranch im Editor | ✅ Union | Bedingungsart blendet die passenden Felder ein (`ec_cond_field_visible`), das Rücklesen ist variantenscharf (vorher las es `kind` als Namen) |

**Eine Adresse für Figuren:** `game/engine/characters.rb` löst Spieler
(`Rune::Player`), dieses Event (Interpreter-Owner) und benannte/nummerierte
Events bzw. NPCs (`Game.events`/`Game.npcs`) einmal für Bedingung (111),
Operand (122) und Position (202) auf. `game/engine/operands.rb` übersetzt die
XP-Wertnamen (Stufe/HP/SP/MaxHP/EXP, str/dex/agi/int/atk/pdef/mdef/eva) auf
Helden- und Gegnerwerte; im Kampf liefert der Kämpfer sie selbst, außerhalb
rechnet `Combat.parameter` sie aus Datenbankwerten und Ausrüstung.
Bildschirmkoordinaten sind eine 3D-Näherung (Kamera folgt dem Spieler,
32 px je Meter, Kamerawinkel dreht die Lage mit).

**XP-Brücke:** `xp_command_bridge.rb` übersetzt jetzt alle Quellen nach
XP-Operandtyp 0..7, `conditional_branch` nach 111 (mit `then`/`else` über
411/412) und `set_event_location` nach 202. Was RGSS nicht ausdrücken kann
(benannte Events, relative Angaben, `self`, andere Figurwerte als die
Blickrichtung), bleibt ausdrücklich Engine-Sache.

**Dateien:** `game/engine/characters.rb` + `operands.rb` (neu),
`event_runtime.rb`, `interpreter.rb` (`QUELLEN`, `figur_versetzen`),
`mapcheck.rb` (Regeln + Vokabular), `rpg/event_commands/` (Port
`character_value`, Bedingungen, Operanden), `xp_command_bridge.rb`,
`src/editor/event_form.h` / `event_command_settings.h` /
`event_command_settings_win.h` / `editor_main.cpp` /
`event_command_catalog.h`, `docs/befehle.json`.
**Nachweis:** `tools/characters_test.rb` (neu), `tools/mapcheck_test.rb`,
`tools/event_commands_engine_test.rb`, `tools/xp_interpreter_test.rb`,
`tools/json_test.cpp`, `tools/sync_test.rb` (Vokabular-Abgleich).

## A8. XP-Defaultscripts als echtes Spielsystem (S1–S8 + Boot-Umstellung) — Priorität: Hoch (zentral)

Dies ist der **Kern von A0**: Die 90 XP-Defaultscripts (`XP-Defaultscript/`)
werden nicht nur analysiert, sondern **tragen das Spiel**. Heute sind sie als
Manifest erfasst und laufen isoliert im Namensraum `XP`; der eigentliche Spiel-
ablauf nutzt noch die vorinstallierten Engine-Module. Stufen aus dem Stufenplan:

| Stufe | Inhalt | Stand |
|---|---|---|
| S1 | Manifest (`xp_manifest.rb`): definition/needs_rgss/blocked | ✅ |
| S2 | Wrapper 000–004 (`GameTemp/System/Switches/Variables/SelfSwitches`) live gekoppelt | ✅ |
| S3 | `RPG::*`-Datenmodell als JSON-Adapter (→ A1) | ✅ |
| S4 | `Bitmap` echt: Dateiladen, blt, draw_text, Pixel (→ A3) | ✅ |
| S5 | `Graphics.freeze/transition` (C++-Frame-Snapshot + Überblendung), Audio-Pitch | ✅ |
| S6 | Szenenadapter: `$scene.main` als Fiber pro Engine-Tick | ✅ |
| S7 | `Window_*`-Klassen (015–031) auf Rune3D-Fenster (→ A3) | ✅ |
| S8 | `Tilemap`/`Plane` als 3D-Adapter (→ A10) | ❌ offen |

**Zusätzlich zur S1–S8-Tabelle — die Boot-Umstellung (der eigentliche Wechsel):**

| Schritt | Inhalt | Stand |
|---|---|---|
| B-1 | Defaultscripts 005–022 (`Game_Screen`…`Game_Player`) laden und an die C++-3D-/GameState-API koppeln statt der Engine-Module | ✅ umgesetzt |
| B-2 | `Interpreter 1–7` (063–069) als echte Befehlsausführung; `interpreter.rb`/`event_runtime.rb` werden zur dünnen Brücke oder ersetzt | ✅ umgesetzt (Kernbefehle) |
| B-3 | `Scene_*` (070–088) stellen den Spielablauf; `scene_*.rb`/`game/main.rb` weichen den Defaultscripts | ✅ umgesetzt (Kernfluss) |
| B-4 | `089 - Main` startet das Spiel als frame-sicherer Fiber im Engine-Takt, ruft `$scene = Scene_Title.new` wie XP und treibt die XP-Szenen | ✅ umgesetzt |
| B-5 | Engine-Module, die dann nur noch 3D-Anbindung sind, klar als Backend markieren; doppelte Spiellogik entfernen | ✅ umgesetzt |

**B-1 umgesetzt (`game/engine/xp_boot.rb`):** Die Game_*-Defaultscripts 005–022
werden als echte Top-Level-Klassen (`::Game_Screen`…`::Game_Player`) geladen und
tragen die `$game_*`-Objekte. Zwei Gruppen: reine Spiellogik
(`Game_Battler`/`Actor`/`Enemy`/`Troop`/`Actors`/`BattleAction`/`Picture`/
`CommonEvent`/`Screen`) läuft unverändert auf dem A1-Datenmodell; die
3D-/Backend-gekoppelten Klassen (`Game_Party`/`Game_Player`/`Game_Map`/
`Game_Screen`) werden per Brücke an `Party`/`Game`/`Rune::Player`/`Passage`/
`Weather` gebunden (String-IDs **und** XP-Integer-Indizes über `RGSS.data_key`).
Die Karten-Sicht liefert `RPG::Map` + `RPG.map_from_json` + `load_data`
(`Data/Map###.rxdata`), damit `Game_Map#setup` wie in XP läuft. Quelle ist
`scripts.json` (F11-editierbar, gepackt) mit Vorrang vor `XP-Defaultscript/`
(Repo); fehlt jede Quelle, bleiben die RGSS::Game*-Wrapper aktiv (Boot-Fallback).
B-5 hat diesen Fallback als Backend markiert und bewusst behalten: ein nacktes
`game/` ohne XP-Scripts (z. B. `runtime_boot_test` in CI) bootet sonst nicht.
Nachweis: `tools/xp_boot_test.rb` (36 Prüfungen).

**B-2 umgesetzt (`game/engine/xp_interpreter.rb` + `xp_command_bridge.rb`):**
Die Interpreter-Defaultscripts 063–069 werden in den Namensraum `XP` geladen
(`XP::Interpreter`, konfliktfrei zur Engine-Klasse `Interpreter`) und sind die
echte RGSS-Befehlsausführung: sie arbeiten `RPG::EventCommand`-Listen
(code/indent/parameters) über die B-1-`$game_*`-Objekte ab. `XPCommandBridge`
übersetzt die JSON-Befehle der Engine nach RGSS – auch verschachtelte
`then`/`else`/`loop`/`break` als flache Liste mit Einzug und den Codes
111/411/412 (Zweig), 112/413/113 (Schleife) – und führt sie über
`XP::Interpreter` aus. Schalter/Variablen führen Rune3D beim Namen, RGSS beim
Integer-Index: die Brücke vergibt stabile IDs (Registry), die S2-Wrapper
`$game_switches`/`$game_variables` lösen registrierte IDs wieder auf den Namen
auf. Der Engine-Interpreter (`interpreter.rb`) wird zur dünnen Brücke:
`switch`/`toggle_switch`/`variable`(konstant)/`gold`/`item` laufen über
`xp_ausfuehren` → `XP::Interpreter`; nicht zuständige Befehle (komplexe
Variablen-Quellen, `self_switch`/`party_member`/`timer` mit Engine-Validierung,
Verzweigungs-/Schleifen-Stapel, Text/Choices/Fenster) bleiben vorerst
Engine-Sache und wandern mit B-3/B-5. Fehlt der XP-Interpreter (Boot-Fallback),
greift automatisch der bisherige Engine-Pfad. Nachweis:
`tools/xp_interpreter_test.rb` (40 Prüfungen: RGSS-Direktausführung, Brücke,
Registry, Zweig/Schleife, Engine-Delegation + Fallback).

**B-3/B-4 umgesetzt (`game/engine/xp_scenes.rb` + `XPSceneBridge`):** Die
Spielablauf-Defaultscripts werden in den Namensraum `XP` geladen: Sprites
(023–026), Spritesets (027–028), Fenster/Pfeile (029–062) und die Szenen
`Scene_Title`…`Scene_Debug` (070–088). Sie bauen auf der RGSS-Grafik (S4/S7)
und den B-1-`$game_*`-Objekten auf. Der Main-Fiber (`089 - Main`) evaluiert
bei geladenen Szenen im `XP`-Namensraum (`XPSceneBridge.eval_main`), damit
`$scene = Scene_Title.new` die XP-Szene trifft; ihr blockierender `main`-Loop
yieldet pro Frame über `Graphics.update` (frame-sicher, kein C++-Loop).
Nachgewiesener Kernfluss: `Scene_Title` → Neues Spiel (`command_new_game`
baut `$game_*`, Karte, Party) → `Scene_Map` (stabil über 30 Frames) →
`Scene_Gameover`; `command_shutdown` setzt `$scene = nil`. Dafür wurde der
RGSS-Vertrag ergänzt: `load_data("Data/Actors.rxdata"…)` liefert die
A1-`RPG::*`-Daten, `RPG::Map` trennt Auto-Play-Flag (bool) und Klang
(`bgm`/`bgs` als `AudioFile`), `GameSystem` führt `map_interpreter`/
`battle_interpreter` und akzeptiert `RPG::AudioFile` sowie `update` ohne dt,
`Graphics.frame_count=`/`frame_reset`, `Viewport#ox`/`oy`/`update`,
`Audio.me_fade`; Top-Level-Aliasse `Game_Temp`…`Game_SelfSwitches` zeigen auf
die S2-Wrapper. Die Engine-Szenen (`scene_*.rb`) bleiben als 3D-Backend und
Fallback erhalten (ohne 089-Fiber treibt `Graphics.scene_update` sie weiter);
die volle 3D-Adaption der Szenen-Inhalte und die XP-`Game_Event`-Brücke für
den Karten-Interpreter folgen mit A5/A6. Nachweis: `tools/xp_scenes_test.rb`
(42 Prüfungen: Laden, `load_data`, RGSS-Vertrag, Einzelfluss, voller Fiber-Fluss).

**B-5 umgesetzt (`game/engine/backend.rb`):** Die Engine-Module sind jetzt klar
nach ihrer Rolle markiert (Zielarchitektur A0): `Backend::ROLLEN` klassifiziert
jedes Modul als `:backend` (3D-/RGSS-Anbindung bzw. Zustands-/Datendienst, den
die XP-Scripts nutzen — bleibt dauerhaft, perspektivisch C++-Bindung) oder
`:uebergang` (Spiellogik, die das gleichnamige XP-Defaultscript trägt — bleibt
als Boot-/Engine-Fallback und wird mit A5/A6 abgelöst). Stand nach B-6:
**40 Backend- / 26 Übergangsgerüst-Module** (66 klassifizierte Module,
`backend.rb` selbst zählt nicht mit); als Backend neu eingeordnet sind
`rgss_figure`, `xp_ingame_bridge` und `xp_menu_bridge` (B-6 — ohne sie blieb
„alle Engine-Module klassifiziert“ rot). Tote Doppellogik ist entfernt:
`launcher.rb` (290 Zeilen, alter Projekt-Launcher, seit AB durch `Scene_Title`
ersetzt, nirgends require't) und `editor.rb` (691 Zeilen, seit Etappe 19t nicht
mehr geladen) sind gelöscht, `tools/editor_test.rb` lud nur den toten Editor und
entfiel (seine Prefab-/Texturprüfungen stehen in `prefabs_test.rb`). Beide
Löschungen standen schon vorher in dieser Datei, lagen aber nicht im Baum —
erst mit B-6 wurden die Prüfungen „kein editor.rb im Laufzeitbaum“ und
„launcher.rb entfernt“ tatsächlich grün.

Die RGSS-Schicht (`rgss.rb`) ist als Backend markiert: die live an
`GameState` gekoppelten Wrapper (`GameTemp`…`GameSelfSwitches`) sind der
Zustand-Backend-Ersatz für XPs Speicher-Arrays (000–004); `GameParty`/
`GamePlayer`/`GameMap`/`GameScreen` sind der Boot-Fallback für ein nacktes
`game/` ohne XP-Scripts und bleiben bewusst erhalten (von `runtime_boot_test`
in CI getestet), im gepackten Spiel tragen die XP-Defaultscripts (B-1). Die
übergangsweisen Spiellogik-Module (`interpreter`/`event_runtime`/`event`/
`battle`/`scene_*`/`shop`/…) bleiben als Fallback, bis die XP-Brücken sie voll
ablösen — ihr Abbau ist an A5/A6 und den weiteren Brücken-Ausbau gekoppelt,
nicht an einen blinden Schnitt, der den getesteten Engine-Pfad bräche.
Nachweis: `tools/backend_test.rb` (23 Prüfungen: Klassifikation vollständig,
`launcher` entfernt, Backend-Module gebootet, Kernzuordnung A0).

**B-6 umgesetzt (Ingame in 100 % RGSS):** Bewegung, Kartenlogik, Menü,
Speichern/Laden, Kampf und Übergänge laufen über die XP-Defaultscripts; die
Engine liefert nur noch Backend und RGSS-Primitive.

| Teil | Datei | Was aus dem Script kommt |
|---|---|---|
| Bewegung | `game/engine/rgss_figure.rb`, `XP-Defaultscript/018–022` | `Input.dir4` → Richtung und Tempo (`move_speed` 1–6 → 0,9…6,2 m/s, Shift = Laufen) gehen als Wunschrichtung an die Physik (`Rune::Player.move_input`). Sperren (Textfenster, Interpreter, Bewegungsroute) frieren den Spieler über `hold_moving` ein. |
| Karten-Takt | `game/engine/xp_ingame_bridge.rb`, `071 - Scene_Map` | `XP::Scene_Map#update` fährt Karte, Interpreter, Auslöser, NPCs und Begegnungen über `Game.update_map_step` — **ein** Takt für beide Wege (Frame-Merker gegen Doppellauf). Die `call_*`-Weiche (Kampf/Laden/Namenseingabe/Menü/Speichern/Debug) und der Begegnungsblock aus 071 bleiben XP-Code. |
| Spieler-Status | `xp_ingame_bridge.rb` (`XPIngamePlayerSync`) | Da die Engine-Brücke `Game_Player#update` bereits ersetzt, ruft die Brücke `update_move` (XP-Steuerung) selbst und spiegelt danach die Physikposition in `@x/@y/real_x/real_y`. Der Begegnungszähler läuft wie in XP pro Kachel (1 m). |
| Menü | `game/engine/xp_menu_bridge.rb`, `072 + 031–060` | `Input::B` → `$game_temp.menu_calling` → `call_menu` → `XP::Scene_Menu` mit den XP-Fenstern. |
| Speichern/Laden | `xp_menu_bridge.rb`, `077–079` | `XP::Scene_Save`/`Scene_Load`/`Window_SaveFile` bedienen die **Projekt-Slots** (`Game_FileSystem` → `Project.save_info`, `Game.save_game/load_game`). Slot-Nummer statt `SaveN.rxdata`; das Fenster zeigt Nummer, Karte, Spielzeit und Datum aus dem Slot. |
| Ende | `xp_menu_bridge.rb`, `080` | „Zum Titel“ läuft über `Game.to_title!` (Karte/Projekt abbauen), Fenster und Bestätigung bleiben XP. |

Bewusste Entscheidungen: **ein Spielstand-Format** (JSON im Projekt, lesbar und
versionsfest — XP-Marshal wird nicht nachgebaut), **ein** Karten-Takt, und
`XP::Game.ingame_rgss = false` schaltet jederzeit auf die Engine-Steuerung
zurück (Fallback bleibt testbar). Namensraum-Falle: in einem Top-Level-Modul
zeigt `Scene_Map` auf die **Engine**-Klasse; die Brücke holt XP-Klassen
deshalb explizit aus `XP`. Nachweis: `tools/rgss_ingame_test.rb`
(47 Prüfungen: Bewegung/Tempo/Sperren, Frame-Merker, `call_*`-Weiche,
Begegnungsregel, Spielstand-Slots, Speicherfenster-Texte, Zähler) inkl.
Sabotage-Gegenproben (entferntes `move_input`, ausgeschalteter Kachel-Zähler,
verschobener Slot-Index, entfernte `call_*`-Weiche, entfernter Super-Fallback
werden alle rot).

**Volle RGSS-Kompatibilität wird erst behauptet, wenn S1–S8 + Boot-Umstellung
getestet sind** — d. h. ein Spiel läuft tatsächlich über die Defaultscripts im
Script-Editor, nicht über vorinstallierten Eigencode. Die Defaultscripts sind
die Basis (im Repo unter `XP-Defaultscript/`) und werden nur für 3D umgeschrieben.

**Dateien:** `game/engine/xp_boot.rb` (neu, B-1), `game/engine/rgss.rb`
(`setup`/`load_data`/`data_key`), `game/engine/rgss_data.rb` (`RPG::Map`/
`map_from_json`), `game/engine/xp_manifest.rb`, `game/engine/scripts.rb`,
`game/engine/graphics.rb`, `game/engine/boot.rb`, `game/main.rb`,
`tools/xp_boot_test.rb` (neu), `tools/xp_contract_test.rb`, `tools/xp_scripts_test.rb`.
B-2: `game/engine/xp_interpreter.rb` (neu, Loader 063–069),
`game/engine/xp_command_bridge.rb` (neu, JSON→RGSS + Registry),
`game/engine/interpreter.rb` (`xp_ausfuehren`-Delegation),
`game/engine/rgss.rb` (ID→Name in `$game_switches`/`$game_variables`),
`tools/xp_interpreter_test.rb` (neu).
B-3/B-4: `game/engine/xp_scenes.rb` (neu, Loader 023–062 + 070–088 +
`XPSceneBridge`), `game/engine/scripts.rb` (`start_main` im XP-Namensraum),
`game/engine/rgss.rb` (`load_data`-Datenbankdateien, `GameSystem`-Interpreter/
AudioFile, `Graphics.frame_count=`/`frame_reset`, `Audio.me_fade`, Aliasse),
`game/engine/rgss_data.rb` (`RPG::Map` bgm/bgs), `game/engine/graphics.rb`
(`Viewport` ox/oy/update), `tools/xp_scenes_test.rb` (neu).
B-5: `game/engine/backend.rb` (neu, Backend-Klassifikation),
`game/engine/launcher.rb` (entfernt, toter Code), `game/engine/rgss.rb`
(Backend-/Fallback-Marker), `game/engine/boot.rb` (`require 'backend'`),
`tools/backend_test.rb` (neu).

## A9. Speichern/Laden & Dateischutz — Priorität: Mittel ✅

- ✅ **RGSS-Anteil im Spielstand** (`game/engine/save_state.rb`, Schlüssel
  `rgss`): `$game_system` (Nachrichten-Position/-Rahmen, Windowskin, Kampf-/
  Menü-Musik, laufende BGM/BGS), Bildschirm-Farbton (`ScreenFx`) und Wetter
  (`Weather`), sowie Bilder (`Pictures` 231-235: Datei/Lage/Zoom/Deckkraft/
  Blend/Ursprung/Drehung/Winkel/Tönung). JSON statt Marshal; alte Spielstände
  ohne `rgss` laden unverändert. Blitz/Wackeln bleiben flüchtig wie in XP.
  `main.rb` sichert beim Speichern und stellt NACH `enter_map` wieder her
  (gespeicherte Musik/Bilder gewinnen gegen die Karten-Vorgaben).
- ✅ **Gesichter in der Slot-Vorschau**: `Project.save_info` liefert `faces`
  (Name + `face_key` der ersten vier Helden); `Scene_File` zeichnet rechts im
  Slot die echte Bilddatei (`Textures.draw_image`) oder die farbige Initialen-
  Fläche (`UI.gesicht`) — wie XP `Scene_File` mit `face_name`.
- ✅ **Atomares `Project.touch`**: Lesen/Parsen unter exklusivem `flock`,
  Schreiben über dieselbe Z8-Routine wie Karten/Spielstände (Temp-Datei +
  Austausch). Ein Abbruch hinterlässt keine verkürzte `system.json` mehr;
  `last_played`-Kompatibilität und das Überspringen gesperrter/beschädigter
  Dateien bleiben erhalten.

**Dateien:** `game/engine/save_state.rb` (neu), `game/engine/project.rb`,
`game/engine/scene_file.rb`, `game/main.rb`, `game/engine/boot.rb`,
`game/engine/backend.rb`, `tools/save_test.rb`, `tools/project_test.rb`.

## A10. Bewusste 3D-Abweichungen (bleiben — dokumentieren, nicht „fixen")

| XP (2D) | Rune3D (3D) | Haltung |
|---|---|---|
| Tilemap/Autotiles | Splat-Weightmap + Höhen | `Tilemap` als Adapter, kein 2D-Kachelraster |
| Charakter-Bitmap (4 Richtungen) | Billboard-Sprites im Raum | echte Figuren-Grafiken statt Quader (Ausbau) |
| Karte scrollen | Kamera-Scroll/Fokus | andere Mechanik, gleiches Ziel |
| Kachel-Passierbarkeit 4 Richtungen | `blocked`-Zonen + Objekt-Hindernisse | 3D-native Lösung |
| `$game_party.steps` pro Kachel | physischer Schritt (0,60 m) | Encounter zählt pro Kachel; `steps` feiner — bewusst |
| Battleback (2D-Bild) | 3D-Kampfumgebung | Karte als Kulisse |

---

# Teil B — Windows-Editor: Design & Bedienbarkeit

Ziel: Der Editor soll sich **so einfach anfühlen wie RPG Maker XP** — klare
Ebenen/Modi, direkte Bedienung auf der Karte, wenig Tipparbeit, sichtbare
Zustände, keine abgeschnittenen Dialoge. Die 3D-Arbeitsfläche bleibt; die
Bedienung wird XP-ähnlicher, nicht 2D nachgebaut.

## B1. Hauptfenster & Layout — Priorität: Hoch

- **Heute:** Palette links über Kartenbaum, 3D-Viewport Mitte, Inspektor rechts,
  Splitter verstellbar. Aufteilung, Fensterplatz, Werkzeug und Projektverlauf
  werden in `editor_settings.json` gemerkt und beim Start wiederhergestellt.
- **Ausbau:**
  - ✅ Fenster-Layout (Spaltenbreiten, Kartenbaumhöhe, Fenstergröße/-position,
    maximiert) in Benutzereinstellungen persistieren (`editor_settings.json`).
  - ✅ Inspektor ein-/ausblendbar und Seitenleisten breiter/schmaler im
    Ansicht-Menü; „Aufteilung zurücksetzen" stellt die Prozentregel wieder her.
  - Bereichsüberschriften und klare visuelle Trennung (XP: Palette oben, Baum
    unten); dunkles/entspanntes Farbschema optional.
  - Statusleiste mit Karte/Koordinaten/Werkzeug/Modus dauerhaft sichtbar.
  - Andockbare Panels (frei verschiebbare Fenster) für kleine Schirme.

**Dateien:** `src/editor/editor_main.cpp`, `main_layout.h`, `main_panel_win.h`,
`editor_settings.h`.

**B1-Teilschritt (gemerkte Aufteilung):** `editor_settings.h` hält die reine
Daten-/Prüflogik (portabel, ohne Win32): Version, Fensterplatz, Spaltenbreiten,
Kartenbaumhöhe, Inspektor-Sichtbarkeit, Ebene/Werkzeug/Maßstab/Raster und ein
Projektverlauf (8 Einträge, neuestes zuerst, doppelte Pfade fallen weg). Jede
Länge ist ein logischer 96-dpi-Wert, die Skalierung macht `main_window_layout`
weiter selbst. Laden ist tolerant: falsche Typen, unsinnige Zahlen oder eine
kaputte Datei ergeben Standardwerte statt eines Startfehlers; unbekannte
Schlüssel bleiben beim Schreiben erhalten. `editor_main.cpp` lädt beim Start,
stellt den Fensterplatz nur wieder her, wenn er auf dem aktuellen Bildschirm
noch greifbar ist (`GetSystemMetrics(SM_CXVIRTUALSCREEN)`), und speichert atomar
beim Schließen sowie nach jeder Layout-Änderung. Ein Fenster, das wegen eines
Startfehlers nie gezeigt wurde, überschreibt den gemerkten Platz nicht; vor dem
ersten `set_mode` wird kein Werkzeug gespeichert (der Projektwechsel beim Start
schreibt schon). Tests: `tools/editor_settings_test.cpp` (69 Prüfungen).

## B2. Werkzeugleiste & Modi — Priorität: Hoch

- **Heute:** fünf Werkzeug-Icons, vier Zeichenformen (Stift/Rechteck/Ellipse/
  Füllen), Modus-Menü (Gelände/Objekte/Events), Maßstab-Menü und das Menü
  „Zeichnen".
- **Ausbau:**
  - ✅ **Zeichenwerkzeuge** Stift / Rechteck / Ellipse als eigene, einrastende
    Knöpfe für Boden- und Höhenpinsel. ⚠️ **Füllen** ist quellseitig ergänzt
    (eine Bodenschicht über die ganze Karte, ein Undo-Schritt, Abnahme offen).
  - ⚠️ **Rechteckige Auswahl (quellseitig umgesetzt, Abnahme offen):** im
    Auswahlwerkzeug auf freiem Boden aufziehen markiert geländefolgend
    Objekte und Event/NPC-Marker. `Entf` löscht den Bereich in einem Undo-
    Schritt, `Strg+D` dupliziert die Objekte um eine Rasterzelle. `Strg+X/C/V`
    überträgt Objekte und Events als Bereichskopie mit erhaltener Anordnung
    (NPCs bewusst ausgenommen); der Zielanker folgt dem aktiven Raster.
    Ausschneiden mit NPCs im Bereich wird sicherheitshalber abgelehnt.
  - ✅ **Ebenen-/Modusgruppe** einrastend mit Icons (Ereignisebene = blauer
    Würfel), synchron mit Menü/Palette; aktive Ebene immer sichtbar.
  - **Bearbeiten-Gruppe**: ✅ Undo/Redo in der Toolbar, ✅ Menü „Zeichnen",
    ✅ Menü „Bearbeiten" (Rückgängig/Wiederholen, Ausschneiden/Kopieren/Einfügen/
    Löschen auf dem gewählten Karten-Marker oder Bereich, Strg+X/C/V/Entf);
    Einträge werden passend zu Auswahl und Zwischenablage aktiviert.
  - ✅ Tooltips mit Tastenkürzel an jedem Knopf; keine ausgegrauten
    Pseudo-Einträge.
  - ⚠️ **Kartenansicht (quellseitig umgesetzt, Abnahme offen):** `Strg+0` wechselt zwischen freier Perspektive und
    orthografischer Draufsicht. In der Draufsicht schieben W/A/S/D und
    Rechtsziehen die Karte; Rad und Q/E ändern die sichtbare Spannweite.
    `F` zentriert die Auswahl. Rendering und alle Picking-Wege teilen sich
    einen portablen `EditorViewRay`, damit Klick und Bild übereinstimmen.
  - ⚠️ **Direkte Objektaktionen (quellseitig umgesetzt, Abnahme offen):** `Strg+D` dupliziert um das aktuelle Raster;
    der Kontextmenüpunkt „Auf Gelände absetzen" entfernt den Y-Versatz, ohne
    die automatische Geländehöhe zu überschreiben. Beides nutzt den bestehenden
    Karten-Snapshot und den benannten Undo-Verlauf.

**Dateien:** `editor_main.cpp` (`create_toolbar`, `TOOLBAR_ITEMS`),
`editor_modes.h`, `icon_alpha.h`, `brush_tools.h`.

**B2-Teilschritt (Zeichenformen):** `brush_tools.h` rechnet die Formen portabel
(`brush_shape_stamps`, `brush_shape_outline`): Anfangs- und Endpunkt des Zugs
werden gerastert, die Fläche wächst um die halbe Pinselgröße, und die Stempel
folgen demselben Abstand wie ein Pinselstrich. Stift bleibt der freie Strich;
Rechteck und Ellipse füllen erst beim Loslassen — mit **einem** Undo-Schritt.
Das Terrain-Budget wird vorab einmal geprüft (dieselbe Engine-Funktion wie
`splat_edit`), damit eine zu große Form nicht für jede Zelle eine Meldung
öffnet; die Stempelzahl ist zusätzlich begrenzt. Beim Ziehen zeigt der
Viewport den echten Umriss. Toolbar und Menü „Zeichnen" rasten gemeinsam ein,
die gewählte Form steht in `editor_settings.json`. Tests: `tools/json_test.cpp`
(Formen) und `tools/editor_settings_test.cpp` (Persistenz).

## B3. Kartenbaum — ✅ umgesetzt

- **Vorher:** Neu/Umbenennen/Löschen, Doppelklick = Eigenschaften, Rechtsklick
  wählt; Ein-/Ausrücken per Tab/Kontextmenü; Drag&Drop-Umhängen; Startkarte
  festlegen; Neue Karte als Unterkarte; Kopieren/Einfügen.
- **Jetzt (XP-Verhalten):**
  - Rechtsklick: ✅ Neue Karte als Unterkarte, ✅ Kopieren/Einfügen, Löschen,
    Eigenschaften, ✅ Startkarte festlegen.
  - ✅ **Karten per Drag&Drop umhängen** (Elternkarte wechseln): Ziehen eines
    Knotens hängt den ganzen Teilbaum als Kind der Zielkarte ein (direkt hinter
    ihr, Tiefe = Ziel+1); Esc/Fangverlust bricht ab. Kern portabel in
    `map_tree_move`/`map_tree_reorder`/`map_tree_block_size` (`map_tree.h`),
    kopflos geprüft (`tools/editor_workflow_test.cpp`). **Dateiliste, Namen und
    Tiefen wandern gemeinsam** (gleiches Block-Remove/Insert), die aktuelle Karte
    wird über den Dateinamen neu aufgelöst; die Reihenfolge wird als `map_order`
    in `system.json` gespeichert und beim Scan wieder angewandt
    (`map_tree_order_permutation`), damit Umhängen einen Neustart übersteht. Die
    modale Zieh-Schleife (`maptree_drag_drop`, `TVN_BEGINDRAG`) wird über den
    Windows-CI-Job compile-geprüft.
  - ✅ **Als Startkarte festlegen** (Rechtsklick): übernimmt die Startposition
    der Karte (`map["start"]`, sonst Kartenmitte) und schreibt `system.json`
    über dieselbe Transaktion wie der Spielerstart; Startkarte fett, Häkchen im
    Menü, 3D-Marker aufgefrischt.
  - ✅ **Neue Karte als Unterkarte** (Rechtsklick): öffnet den Neue-Karte-Dialog
    mit vorgemerkter Elternkarte; nach dem Anlegen wird die neue Karte direkt
    hinter die Elternkarte gehängt (Tiefe = Eltern+1, dieselbe Zielrechnung wie
    Drag&Drop, `maptree_move` speichert Tiefen + Reihenfolge). Nur aktiv, wenn
    die Elternkarte noch Platz in der Tiefe hat.
  - ✅ **Kopieren/Einfügen** (Rechtsklick): „Karte kopieren" merkt die Quelle in
    der Ablage; „Karte einfügen" legt eine neue Kartendatei mit frischer ID an
    (Inhalt der Quelle, Name + „ (Kopie)") und hängt sie als Geschwister auf
    gleicher Tiefe hinter den Quellen-Teilbaum (`maptree_move`, speichert Tiefen
    + Reihenfolge). Mehrfaches Einfügen möglich; die Kopie wird aktuell.
  - ✅ **Karten-Gruppen (Ordner)**: „Neue Gruppe" legt einen Ordner an, „Gruppe
    auflösen" entfernt ihn und rückt die Kinder eine Ebene aus. Gruppen stehen
    als `map_groups` in `system.json`; die Baumreihenfolge (`map_order`) mischt
    Karten und Gruppen über Schlüssel (`gruppe:<id>`), die Tiefen in `map_tree`.
    Doppelklick auf das Label benennt um, Ordner-Icon klappt mit auf/zu.
    Löschen eines Ordners nimmt seinen ganzen Teilbaum mit.
  - ✅ **Icon je Karte**: 9 Icons (Wurzel, Ast, Blatt, Startkarte, Ordner,
    Ordner offen, Dungeon, Stadt, Welt); frei wählbar sind Blatt/Dungeon/Stadt/
    Welt über das Kontextmenü, gespeichert als `map_icons` in `system.json`.
    Startkarte behält ihren Stern, Ordner ihr Ordner-Icon.
  - ✅ **Mehrfachauswahl für Löschen/Verschieben**: Klick ersetzt (mit Anker),
    Strg schaltet einzelne Zeilen, Shift nimmt den Bereich, Strg+Shift addiert
    ihn; Strg+A wählt alles, Entf löscht die Auswahl. Ein-/Ausrücken, Drag&Drop
    und Löschen arbeiten auf der ganzen Auswahl; überdeckte Kinder werden nicht
    doppelt verschoben. Löschen fragt mit Zeilenzahl und Kartenliste und
    entfernt die Dateien zuerst — bei Abbruch bleibt der Baum unverändert.
    Kern portabel in `map_tree_document.h`/`map_tree_rows.h`, kopflos geprüft.

**Dateien:** `main_tree_win.h`, `map_tree.h`, `map_tree_document.h`,
`map_tree_rows.h`, `map_tree_icons.h`, `editor_main.cpp` (Baum-Aktionen),
`tools/editor_workflow_test.cpp`.

## B4. Event-Editor (F6) & Befehls-Einstellfenster — Priorität: Hoch

- **Heute:** Seiten/Bedingungen/Trigger, 104 Befehle, F6-Picker mit 3 Tabs,
  Einstellfenster je Befehl; Zweige/Leer-Slots anklickbar.
- **Ausbau:**
  - ✅ **Grafische Listen-Editoren** statt Mehrzeiler für Wahlzweige, Shop-Waren
    und Bewegungsroute/MoveSteps: Liste mit Hinzu/Ersetzen/Löschen/Hoch/Runter,
    Auswahl lädt den Eintrag ins Eingabefeld. Serialisierung bleibt eine Zeile je
    Eintrag (`ec_list_split`/`ec_list_join`, portabel in `event_command_list_editor.h`,
    kopflos geprüft); die Engine liest die Befehle unverändert. ⚠️ Wegpunkte per
    Karten-Klick/Icons ist eine weitere Ausbaustufe.
  - **Diskriminierte Unions / Tabs je Variante:** ConditionalBranch
    (Bedingungsart → passende Felder, `then`/`else` automatisch anlegen ✅),
    ControlVariables-Operand ✅, MoveStep, ForceAction, Targets.
    **B4-Teilschritt (ControlVariables-Operand):** Das Einstellfenster zeigt die
    Operation jetzt als `set/add/sub/mul/div/mod` (vorher fälschlich die
    Vergleichsoperatoren) und blendet die Quell-ID (`src`) nur bei Quelle
    `variable`/`item` ein (`ec_variable_src_visible`, portabel + kopflos geprüft);
    Quellenwechsel aktualisiert die Sichtbarkeit live. Serialisierung unverändert
    (`event_command_prepare` schreibt `src` ohnehin nur für diese Quellen).
    ⚠️ ConditionalBranch-/MoveStep-/ForceAction-Tabs folgen (deren Feld-Rücklesen
    ist noch nicht variantenscharf genug).
    **B4-Teilschritt (Zweig-Vertrag):** `event_cmd_has_branches` listet jetzt
    alle zehn Wenn-Typen (`if_switch/variable/self_switch/gold/item/script/
    battle_result/actor/button`, `conditional_branch`). Issue-Scan (F10),
    Baum-Einfügepunkte (F6) und Pfadauflösung teilen sich die Regel; jeder neue
    Wenn-Befehl bekommt sofort leere `then`/`else`, bestehende Zweige bleiben
    beim Feld-Patch erhalten. `if_battle_result` trägt seine Schlüssel
    (`result/then/else`) jetzt auch in `event_command_keys`. Tests:
    `tools/json_test.cpp` (Anlegen/Patchen/Auflösen je Typ) und
    `tools/editor_workflow_test.cpp` (Regel-Abdeckung).
  - **Event-Bedienung auf der Karte:** Doppelklick auf freies Feld = neues Event
    (✅), Ziehen verschiebt (✅), **Rechtsklick-Kontextmenü** ✅ (Bearbeiten/Neu/
    Kopieren/Einfügen/Löschen/Startposition).
    ⚠️ **Event-Vorlagen (quellseitig umgesetzt, Abnahme offen):** Text-NPC,
    Truhe, Tür und Schalter auf freiem Boden in der Ereignisebene. Truhe/Tür/
    Schalter enthalten Self-Switch A und eine bedingte zweite Seite; die Truhe
    gibt zusätzlich einen Heiltrank. Alle Vorlagen sind normale F6-Daten, kein
    versteckter Skript-Hook, und entstehen in einem benannten Undo-Schritt.
    **B4-Teilschritt (Kontextmenü):** Rechtsklick auf einen Event-/NPC-Marker
    (oder die Ereignisebene auf freiem Boden) öffnet ein eigenes Menü. Die
    aktiven Einträge entscheidet portabel `map_context_actions`
    (`map_interaction.h`); Kopieren/Einfügen nutzen eine tiefe Event-Zwischen-
    ablage (`event_clipboard.h`, `event_paste_prepare`: neue ID, freier Name,
    Zielposition, Seiten/Befehle bleiben). Löschen und Einfügen je ein Undo-
    Schritt; das Ziel wird nach der Menüwahl erneut geprüft. Tests:
    `tools/json_test.cpp` (Ablage tief, Einfügen, Kontext-Entscheidung).
  - Befehlsliste: ✅ **Kopieren/Einfügen von Befehlen** (Rechtsklick, tiefe
    Kopie inkl. Zweigen; `event_command_insert_copy` in `event_form.h`, kopflos
    geprüft) und ganzen Events (siehe Kontextmenü). ✅ **Suchen/Filter**
    (Suchfeld über der Liste, Teilstring ohne Groß/Klein; Filter wird bei
    Ereignis-/Seitenwechsel zurückgesetzt), ✅ **Mehrfachauswahl**
    (Strg/Umschalt+Klick, „Alle auswählen" und echtes **Strg+A** in der Liste)
    mit Mehrfach-Löschen und Block-Verschieben, ✅ **Umsortieren per Drag** (Listbox-Subclass). Portable
    Kerne in `event_command_list.h` (`event_command_filter_rows`,
    `event_command_remove_selected`, `event_command_move_selected`), kopflos
    geprüft in `tools/json_test.cpp`.
  - ✅ **Seitenvorschau** (Bedingungen als lesbare Zeile) mit Trigger je Seite:
    `event_page_preview.h` rendert Nummer, Trigger (Aktion/Berührung/Automatisch/
    Parallel) und Bedingungen (Schalter mit an/aus, Variable mit Vergleich und
    Wert, Self-Switch mit Buchstabe). F6-Seitenliste nutzt sie; kopflos geprüft
    in `tools/json_test.cpp`. ✅ **Trigger als Icon** (Owner-Draw der Seitenliste,
    `event_trigger_icon` portabel + GDI-Form je Trigger).

**Dateien:** `event_command_settings.h`, `event_command_settings_win.h`,
`event_form.h`, `event_templates.h`, `event_view_win.h`, `map_interaction.h`.

## B5. Datenbank (F9) — Priorität: Hoch

- **Heute:** 13 Register in XP-Reihenfolge, Liste links/ Formular rechts.
  F9 ist jetzt **scrollbar und am Rand veränderbar** (Rand-Resize, Rad/Shift-Rad,
  DPI-Wechsel, Fokus-Nachführung, Tabulator) — untere Knöpfe bleiben auf kleinen
  Schirmen und bei 150–200 % DPI erreichbar. **Alle 13 Register wirken.**
- **Ausbau:**
  - ✅ **Scrollbarer, resizable F9-Dialog** über dasselbe Framework wie F6
    (`event_view_win.h`). ✅ **F7 (Tileset) ebenso**: der alte feste Rahmen von
    674 px schnitt die rechte Spalte ab (die Flächenliste endet bei x=700) — jetzt
    trägt der Dialog seine Inhaltsfläche 712×450 (`tileset_layout.h`, kopflos
    geprüft) und scrollt/resized samt DPI-Wechsel und Tabulator-Navigation.
    ✅ **F11 (Script-Editor)** ist resizable und DPI-sicher, **fließt aber um statt
    zu scrollen** (für einen Code-Editor besser: die Codefläche wächst mit). Die
    gesamte Rechteck-Rechnung steht jetzt portabel in `script_layout.h` und ist
    kopflos geprüft: bei Mindestgröße und bei 100/125/150/200 % DPI schneidet kein
    Control ab, Zeilennummern bleiben auf ein Drittel begrenzt, die unteren Knöpfe
    überlappen nicht. ✅ **F2 (Karten-Eigenschaften) und „Neue Karte"** nutzen
    jetzt ebenfalls den Ausschnitt: das gemeinsame `dlg_*`-Gerüst trägt die
    Inhaltsflächen 580×470 bzw. 370×214 (`map_dialog_layout.h`, kopflos geprüft),
    Rand-Resize, Mausrad, DPI-Wechsel und Fokus-Nachführung. Die Reiter-Sichtbarkeit
    bleibt dabei unberührt. Damit ist der Rahmen für **alle** Hauptdialoge da.
  - ✅ **Registerkarten Schalter/Variablen**: zwei zusätzliche Register HINTER den
    13 XP-Bereichen (XP-Reihenfolge und -Katalog bleiben unverändert) listen alle
    999 Nummern zum Umbenennen. Der Name ist die Adresse der Engine, darum wird
    ein doppelter Name abgelehnt statt stillschweigend aliased; leerer Name macht
    die Nummer wieder unbenannt. Feste Größe: Neu/Löschen/Kopieren/„Anzahl…" sind
    gesperrt. Persistenz bleibt `database.json["switches"/"variables"]` — ein
    unbenanntes Register erzeugt keinen neuen Schlüssel, nicht darstellbare
    Altdaten bleiben stehen. Portabel `database_numbered_rename` /
    `database_numbered_named_count` (`database_catalog.h`), 20 kopflose Tests.
  - ✅ **Auswahlfelder als Dropdowns** (statt Textfeld mit Werteliste) für
    Art/Ziel/Platz/Klasse: Choice-Felder nutzen ein editierbares ComboBox
    (CBS_DROPDOWN) mit den gültigen Werten aus dem Katalog; der Textfluss
    (Lesen/Schreiben/Prüfen) bleibt unverändert, unbekannte Altwerte bleiben
    erhalten. Werteliste steckt im Dropdown, nicht mehr in der Beschriftung.
  - ✅ **„Change Maximum"** für Listengrößen (XP-Verhalten): Knopf „Anzahl…"
    setzt die Liste auf eine feste Zahl (0–9999); Wachsen legt Vorgaben-Einträge
    mit freien IDs an, Schrumpfen entfernt die letzten nach Rückfrage. Portabel
    `database_resize_list` (`database_catalog.h`), kopflos geprüft.
  - ✅ **Spielwirkung für Waffen, Rüstungen und Klassen.** Der Feldvertrag zwischen
    F9 und Engine war gebrochen: F9 pflegt bei Waffen `kind` als Waffenart
    (sword/axe/…), die Engine erkannte eine Waffe aber nur an `kind == "weapon"` —
    eine im Editor angelegte Waffe blieb wirkungslos. Jetzt zählt der **Platz**
    (`Combat.waffe?`, `equip_slot`), Altdaten mit `kind: "weapon"` gelten weiter.
    F9-Werte `spi`/`agi` wirken wie `int_plus`/`agi_plus` (XP-Feldnamen haben
    Vorrang), Waffen können `element_set` tragen, Rüstungen `eva`. Der
    Rüstungsplatz `slot` wird eingehalten (`shield/head/body` → Rüstung,
    `accessory` → Schmuck), die Klasse begrenzt die erlaubte Ausrüstung
    (`Party.equipment_allowed?`; leere Liste = alles erlaubt) und ihre
    Kampfposition dämpft **körperliche** Treffer (`Combat.positions_schutz`:
    front/middle/back = 100/85/70 %). `Scene_Equip` bietet nur noch erlaubte
    Stücke an und meldet Ablehnungen. Kopflos geprüft in `tools/combat_test.rb`,
    `tools/party_test.rb`, `tools/battle_a6_test.rb`.
  - ✅ **Spielwirkung für Animationen.** `game/engine/animations.rb` liest den
    Eintrag (Nummer, Name oder Schlüssel) und macht daraus eine Effekt-
    beschreibung: `frames` → Partikelzahl (4..64), `duration` → Lebensdauer in
    Sekunden (Frames/40), `position` → Höhenversatz bzw. Bildschirmmitte,
    `color` → Farbe, `se` → Klang (auch XP-AudioFile mit Lautstärke). Kampf
    (XP 337, `Battle.animation_an`/`animation_at`) und Karte (XP 207,
    `MapEffects.show_animation`) spielen dieselbe Beschreibung; ein unbekannter
    Schlüssel bleibt beim bisherigen Standard. XP-Altdaten gelten weiter
    (`frame_max`, numerische `position` 0..3, `animation_name` als `sheet`).
    ✅ **C13 Textur-Partikel:** `sheet` (XP `animation_name`) wird als Texturname
    über `Animations.werte['sheet']` → `Effects.burst(texture:)` → `Gfx.box`
    (11. Argument, rohe UV) gereicht; die Partikelbox trägt dann die Textur,
    die Farbe tönt sie. Ohne gepflegte Farbe gilt Weiss (echte Textur), ohne
    geladene Textur bleibt der Effekt farbig. Kopflos geprüft in
    `tools/animations_test.rb` und `tools/effects_test.rb`.
  - ✅ **Spielwirkung für das System-Register.** `game/engine/system_settings.rb`
    liest den Einzeldatensatz: `party` wählt die Startparty (F9 nennt Helden-IDs,
    XP `party_members` zählt 1-basiert; leer = alle, eine Liste ohne Treffer
    lässt niemanden allein), `title_bgm` spielt `Scene_Title`, `battle_bgm`
    `Battle.musik_start` (ohne `$game_system`), `gameover_me` `Scene_Gameover`,
    `cursor_se`/`cancel_se` ersetzen die eingebauten Menüklänge samt Lautstärke.
    F9 schreibt einen nackten Namen, XP einen AudioFile-Hash — beides gilt, ein
    leerer Name heißt „nicht gepflegt" und ändert nichts. Der RGSS-Adapter
    (`rgss_data.rb`) übersetzt beides nach `$data_system`, damit auch die
    XP-Defaultscripts die Pflege sehen. Kopflos geprüft in
    `tools/system_settings_test.rb`, dazu Startparty-Prüfungen in
    `database_register_test.rb` und Menüklänge in `scenes_test.rb`.
  - ✅ **Spielwirkung für Tilesets als Boden-Vorlagen.** Rune3D malt Gelände
    statt Kacheln zu setzen, darum ist ein Tileset hier eine benannte Boden-
    vorgabe: `game/engine/tilesets.rb` löst `terrain.tileset` (Name, Schlüssel
    oder Nummer) auf — ohne Namen gilt die erste Vorlage als Projektvorgabe.
    `texture`/`tile` füllen, was die Karte nicht selbst pflegt; ein Kartenwert
    hat immer Vorrang (auch ein ungültiger, damit das Binding ihn melden kann).
    `splats` ist die Texturpalette der Vorlage (`Tilesets.palette`) für F7 und
    Scripte; die gemalten Flächen bleiben in `terrain.splats` der Karte.
    Kopflos geprüft in `tools/tilesets_test.rb` und im Bodenaufbau von
    `tools/menu_test.rb`.
  - ✅ **XP-Lernliste der Klasse** in der Engine: `Party.lernen_bei_stufe`
    lernt beim Setup alle Klassen-Fertigkeiten bis zur Startstufe und beim
    Aufstieg (`level_up!`/`level_up_aus_kurve`) genau die der neuen Stufe
    (`classes[].learnings`, `skill_id` als ID oder Name; kopflos geprüft in
    `tools/level_up_test.rb`). ✅ **F9-Feld** pflegt die Lernliste als
    „Stufe:Fertigkeit"-Paare (eigener Feldtyp `Learnings`, verlustfrei,
    optional für Altdaten; kopflos geprüft in `tools/json_test.cpp`).
  - Offen im Umfeld: ein Vorlagen-Wähler in F7 (bisher wird `terrain.tileset`
    in der Karte gepflegt). Die Textur-Partikel für `animations.sheet` sind
    seit C13 umgesetzt (siehe oben).
  - ✅ **Doppelklick** auf einen Eintrag stellt den Fokus ins erste bearbeitbare
    Formularfeld; **Rechtsklick** öffnet ein Kontextmenü Neu/Kopieren/Löschen
    (Kopieren dupliziert mit neuer freier ID, portabel `database_duplicate_entry`,
    kopflos geprüft). Pfeile navigieren die Liste nativ (LBS_NOTIFY). ⚠️ Umsortieren
    per Pfeiltasten (Reihenfolge der ID-Liste) ist bewusst zurückgestellt.

**Dateien:** `database_catalog.h`, `database_layout.h`, `database_form.h`,
`event_numbered_registry.h`, `editor_main.cpp` (`open_database_dialog`).

**B5-Teilschritt (scrollbares F9):** Das F6-Framework trägt jetzt eine freie
Inhaltsgröße (`EventViewState::content_width/content_height`, Standard bleiben
die F6-Maße). Die Datenbank trägt ihre feste Fläche von 964×744 logischen
Pixeln ein; alle Kinder werden über `event_view_add` registriert, damit
Scrollen, Rand-Resize und DPI-Wechsel sie aus ihren 96-DPI-Positionen neu
setzen. `event_view_message` behandelt Fenster-Scrollleisten, Mausrad
(Shift = waagerecht), Mindestgröße, Monitorwechsel und DPI; die Hauptschleife
gibt F9 Tabulator-Navigation und führt den Fokus im Ausschnitt nach. Die
Startgröße rechnet die Scrollleistenbreite mit ein — sonst fehlen unten rechts
genau die Knöpfe, die man erreichen will. Tests: `tools/json_test.cpp`
(portabel: Scrollweg, erreichbare Knöpfe; Windows: eigene Inhaltsgröße).

## B6. Script-Editor (F11) — Priorität: Mittel

- **Heute:** nummerierte Liste, Suche/Ersetzen, Rechtsklick, RGSS-Code;
  **Syntaxfarben** für Schlüsselwörter, Kommentare, Strings, Zahlen, Symbole,
  Konstanten sowie globale/Instanz-Variablen.
- **Ausbau:**
  - **Syntax-Highlighting** (✅): portabler Tokenizer in `script_syntax.h`,
    Umsetzung im Codebereich über RichEdit (`Msftedit.dll`). Fehlt die DLL,
    bleibt er ein schlichtes `Edit` — dann ohne Farben, aber voll bedienbar.
    Rein darstellend: der Text wird nie verändert, und die Auswahl bleibt stehen.
    Die Byte-Bereiche des Tokenizers werden nach UTF-16 umgesetzt, damit Umlaute
    und Surrogatpaare die Farben nicht verschieben. Bewusst gefärbt wird beim
    Laden/Wechseln/Neuladen eines Scripts, nicht bei jedem Tastendruck — das
    Einfärben erzeugt Undo-Schritte, und ein Undo darf nie eine Farbe statt der
    eigenen Eingabe zurücknehmen. Skripte über 256 KiB bleiben ungefärbt.
    Offen: Regex-Literale, Heredocs und `%w[]` werden nicht eigens erkannt.
  - Zeilennummern-Spalte (✅), aktuelle Zeile/Spalte (✅), Fehlerzeile markieren (✅).
  - **Suche über alle Skripte** (✅): Knopf „Alle Scripts“ neben „Weiter“ öffnet
    eine Trefferliste (`script_search.h` + `script_search_win.h`). Doppelklick
    oder „Springen“ wählt das Script und markiert die Fundstelle; Esc schließt.
    Der Schalter **„Groß/klein beachten“** gilt für Suche *und* Ersetzen, damit
    Trefferliste und Ersetzungsplan nie auseinanderlaufen; Vorgabe ist **exakte
    Schreibweise**. Abgeschaltet wird wie bei F3 ASCII-ignoriert (Umlaute werden
    nicht gefaltet). Die Byte-Position wird in die CRLF-Anzeige des Edit-Felds
    umgesetzt, Zeile/Spalte zählen UTF-16-Einheiten wie die Cursor-Anzeige.
    Vor dem Sprung werden offene Änderungen übernommen und die Fundstelle neu
    bestimmt, falls der Code inzwischen verschoben wurde. Geschützte Scripts
    werden mit durchsucht, aber nicht angesprungen. Mehr als 2000 Treffer werden
    nur gezählt.
  - **Ersetzen über alle Skripte** (✅): „Alle ersetzen…“ im Trefferfenster.
    Zweistufig — erst ein Plan (`script_replace_plan`), dann eine Rückfrage, die
    die Zahl der Ersetzungen, die betroffenen Scripts mit Namen, übersprungene
    Treffer und den Ersetzungstext nennt; Standardantwort ist **Nein**. Erst
    Speichern schreibt `scripts.json`, „Neu laden“ verwirft alles.
    Es wird **nur der Treffer** ersetzt: Zeilenenden, Namen, `autoload` und
    `xp_default` bleiben bytegleich, insbesondere wird nicht das ganze Script
    auf LF umgeschrieben. Geschützte/mehrdeutige `code`-Felder bleiben
    unangetastet; Ergebnisse über der Editor-Grenze werden übersprungen statt
    abgeschnitten. Geschrieben wird erst, wenn alle Ersatztexte geprüft sind —
    ein Fehler lässt das Dokument ganz unverändert. Eingefügter Ersatz wird
    nicht erneut durchsucht. Nach dem Ersetzen werden Anzeige und Vergleichsstand
    neu aus dem Dokument gelesen, damit ein späteres „Übernehmen“ den alten Text
    nicht zurückschreibt.
    **Warum exakte Schreibweise Vorgabe ist:** groß/klein-ignoriertes Ersetzen
    überschreibt die Original-Schreibweise (`DEFAULT` → `defAULT`) und ist damit
    nicht rückholbar. Kopflos an den echten 90 XP-Defaultscripts geprüft: Hin-
    und Rück-Ersetzen ist bytegleich, Metadaten und Zeilenenden bleiben gleich.
  - **Sprung zur Fehlerzeile** (✅): `script_error.h` liest Script und Zeile aus
    der Syntaxprüfung (`F11:N:`) und aus dem Text des Fensters
    „Rune3D - Script-Fehler“ — Kopfzeile `Script 'Name' Zeile N:`, Backtrace
    `Script 'Name':N:in 'update'` und roh `Section###:N:`. Nach der
    Syntaxprüfung wird die gemeldete Zeile angesprungen und in der Randspalte
    rot markiert; **Strg+G** nimmt eine Zeilennummer oder die eingefügte Meldung
    und wechselt bei Bedarf das Script. `Section###` wird wie `load_project`
    gezählt (nur `autoload`, XP 89 läuft als Fiber und fehlt). Die Syntaxprüfung
    liest bewusst nur ihre eigene `F11:`-Form, damit geprüfter Code wie
    `Script 'x':1` die Zeile nicht verfälscht. Die Markierung gilt nur für das
    geladene Script und wird beim Wechsel verworfen.
    Offen: Laufzeitfehler automatisch vom Spielprozess in den Editor melden
    (bisher wird die Meldung kopiert und eingefügt).
  - **Scriptliste bearbeiten** (✅): Neu/Löschen, Autoload-Flag und jetzt
    Kopieren/Einfügen/Duplizieren sowie Reihenfolge per **Drag** und
    **Alt+Hoch/Runter** (`script_list_ops.h`). Rechtsklick bietet alles, dazu
    Strg+C/V/D. Die Ablage überlebt das Schließen des Editors.
    Zwei Schutzregeln für die tragenden Defaultscripts: eine Kopie verliert
    `xp_default` (nicht zwei Ansprüche auf eine XP-Sektion) und ihr `autoload`
    ist aus — sie läuft nicht still mit. Der Name wird **vorangestellt**
    („Kopie von X“), weil `Scripts.main_script?` den Systemeinstieg am
    Namensanfang erkennt: „089 - Main (Kopie)“ würde weiter als Main gelten und
    `@main_code` überschreiben, auch ohne autoload. Beim Umhängen wird kein
    Eintrag inhaltlich verändert (`xp_default`/`autoload` bleiben bytegleich).
    Quelle eines Drags ist immer die aktuelle Auswahl, nicht eine gemerkte
    Zeile — nach dem Klick lädt der Editor nach und baut die Liste neu auf.
    Offene Änderungen werden beim Loslassen übernommen, bevor umgehängt wird;
    während des Ziehens wird die Auswahl nicht nachgeführt.
  - Optional: einfache Autovervollständigung der RGSS-API (`$game_*`, Klassen).

**Dateien:** `script_dialog_win.h`, `script_document.h`, `scripts.rb`.

## B7. Tileset/Grafik (F7) & Material (F3) — ✅ umgesetzt

- **Vorher:** F7 Boden-Textur/Kachelgröße/eigene Kacheln; F3 Materialbasis mit
  Import; F5 zeigt 2D-Prefab-Silhouette. Der Asset-Browser war eine reine
  Textliste ohne Bildvorschau; Boden-Flächen hatten harte Kanten.
- **Jetzt:**
  - ✅ **Tileset-Editor mit Grafikvorschau im 8-Spalten-Raster** (XP): eigene
    Spalte rechts in F7 zeigt das Tileset-Bild aus `pictures/tilesets` im
    8-Spalten-Raster mit Gitterlinien, Auswahlrahmen und Terrain-Ziffer je
    Kachel. Kachelgröße 32/48/64 px umschaltbar, Klick wählt eine Kachel,
    Infozeile nennt Kachel, Zeile/Spalte und die XP-Tilemap-ID (ab 384).
    Rechnung portabel in `tileset_grid.h` (Bildprüfung, Ausschnitte,
    Autotile-Plätze/Frames, Nachbarschaftsmaske, Terrain-Tags 0..7,
    Vorschau-Skalierung und Trefferrechnung).
  - ✅ **Terrain-Felder sichtbar und pflegbar:** Terrain-Tag je Kachel (0..7)
    im Dialog setzbar; gespeichert wird im Projekt (`system.json` → `tileset`
    mit `image`, `tile_size`, `columns`, `terrain_tags`) — wie in XP gehört das
    Tileset zum System, die Karte verweist nur darauf.
  - ✅ **Grafik-Asset-Browser** (`graphic_browser_win.h`) für alle 11 Bild-
    sammlungen (Tilesets/Charaktere/Gesichter/Bilder/Animationen/Battler/
    Fenster/Übergänge/Panoramen/Nebel/Kampfhintergründe): Sammlungs-Umschalter,
    Ordnerstruktur (Unterordner betreten, „Hoch", „Neuer Ordner"), echte
    Bildvorschau mit Transparenz-Schachbrett und Pixelmaßen, **Import per
    Drag&Drop** aus dem Explorer sowie „Importieren...". Vorhandene Dateien
    werden nie überschrieben (`asset_free_name` hängt `_2`, `_3` an).
    Regeln portabel in `asset_catalog.h`.
  - ✅ **Weiche Boden-Übergänge im Terrain-Shader** statt harter Splat-Ränder:
    `terrain_blend.h` berechnet je Vertex zwei Atlas-Zellen und ein
    smoothstep-Gewicht; `MeshVertex` trägt `uv2`/`blend`, der Pixel-Shader
    mischt beide. Quad-Zahl und Splat-Reihenfolge bleiben unverändert, ohne
    Übergangsbreite (0) ist der Aufbau bytegleich zum alten Stand.
  - ✅ **Einheitliche Material-/Grafikverweise:** Übergangsbreite läuft durch
    dieselbe Kette wie Textur/Kachelgröße (Karte → F9-Vorlage → Vorgabe):
    `terrain.blend`, F9-Register Tilesets (`blend`, optional `image`),
    `Tilesets.uebergang`/`Tilesets.bild`, F7-Feld „Übergang (m)".
    Aus Ruby nutzbar über `Rune::Gfx.terrain_blend=` / `Rune::Gfx.terrain_blend`.
- **Bewusst unverändert:** der bestehende `ec_browse_asset` bleibt für Audio
  (`bgms`/`bgss`/`ses`) zuständig; `Rune::Gfx.terrain_splats` behält seine
  2-stellige Signatur, damit eigene Aufrufe weiter gelten.

**Dateien:** `tileset_grid.h`, `asset_catalog.h`, `graphic_browser_win.h`,
`world/terrain_blend.h`, `tile_form.h`, `terrain_preview.h`, `tileset_layout.h`,
`database_catalog.h`, `game/engine/tilesets.rb`, `src/gfx/mesh_vertex.h`,
`src/gfx/renderer.cpp`, `src/world/terrain.cpp`, `src/ruby/vm.cpp`.
**Tests:** `tools/tileset_test.cpp` (50), `tools/terrain_test.cpp` (70),
`tools/tilesets_test.rb`, `tools/json_test.cpp` (F7-Layout, Blend-Vorschau,
Blend-Formular).

## B8. Playtest & Diagnose (F4/F10) — Priorität: Mittel

- **Heute:** Playtest sperrt den Editor mit Fenster „Playtest läuft" + Beenden
  (✅ neu); ✅ Playtest-Optionen (Umschalt+F4); F10 Issue-Scan; Fehlerindicator
  oben rechts.
- **Ausbau:**
  - ✅ **Playtest-Optionen** (Umschalt+F4 oder Datei → „Playtest-Optionen..."):
    Startkarte (aktuelle Editor-Karte / Projekt-Startkarte / feste Karte),
    Startposition X/Z, Blickrichtung in Grad, Titelbild zeigen, Debug-Modus
    (`$DEBUG`), Kampf-Test mit Truppe (Auswahl aus `database.json`, frei
    ergänzbar). „Starten" übernimmt und startet, „Nur speichern" übernimmt
    ohne Start; **F4 startet weiter sofort** mit den gespeicherten Werten.
    Die Optionen liegen in `editor_settings.json` (`playtest`, nur geschrieben
    wenn geändert) und werden als Spielargumente übergeben
    (`--start-x/--start-z/--start-yaw/--title/--debug/--battle`), vom
    Spielprozess in ENV-Variablen umgesetzt (`RUNE_PLAYTEST_*`) und dort von
    `game/engine/playtest.rb` **einmalig** gelesen und gelöscht — ein
    Neustart im Spiel (F5) wiederholt die Optionen nicht. Der Kampf-Test
    läuft über `Game.battle_start` (XP-Szenenwechsel bleibt intact) und ist
    ohne Titelbild möglich; Titel + Kampf schließen sich aus. Das Fenster
    „Playtest läuft" zeigt die aktiven Optionen in einer Zeile.
    **Portabel geprüft:** `tools/playtest_options_test.cpp` (43: Prüfung,
    Argumentbau, Kurzfassung, JSON-Roundtrip, Dialogfläche, Einstellungen),
    `tools/playtest_test.rb` (ENV-Lesen, UTF-8, Startüberschreibung, Debug,
    Kampf, Reset), `tools/windows_path_test.cpp` (10 neue CLI-Verträge:
    Position nur paarweise, Zusatzoptionen brauchen `--project`, Duplikate,
    Unicode-Truppen, Kampf vs. Titel, Altregeln unverändert).
  - **F10 als Live-Problemliste:** ✅ Severity-Filter (Combo „Alle Probleme /
    Nur Fehler / Nur Warnungen" im Probleme-Dialog, Auswahl bleibt über einen
    Neu-Scan erhalten, Kopfzeile zeigt „X von Y"). ✅ **Doppelklick springt zum
    Auslöser**: der Scan verortet jeden Fund (`IssueLocation`: Event-/Objekt-
    Index, Seite, Oberbefehl); Objekt-Funde wählen das Objekt in der Liste,
    Event-Funde öffnen F6 mit Seite und Oberbefehl (`pb_jump_to`, offene
    Eingaben werden vorher aufgelöst). ✅ Backend in `Issues`:
    `filter(severity:, area:)`, `counts` und optionale `location`
    (`map`/`event`/`path`/`object`/`command`) je Meldung — kopflos geprüft
    (`tools/issues_test.rb`).
  - ✅ **MapCheck-Regeln sichtbar + „alle beheben"-Hinweise:** der Probleme-Dialog
    hat einen Knopf „Regeln & Hinweise", der den portablen Katalog
    `editor/issue_rules.h` zeigt: 23 Regeln in 8 Bereichen (Objekte,
    Block-Zonen, Erreichbarkeit, Zufallskämpfe, Gelände, Atmosphäre, Events,
    Befehle — je mit typischer Schwere) und danach je Bereich einen Hinweis,
    wie sich die Funde beheben lassen (welcher Dialog/welches Feld). Der
    Katalog beschreibt, WAS der Scan prüft und WIE man es korrigiert; die
    Prüfung bleibt bei `issues_scan_map`/`issues_scan_commands` (Spiegel von
    `game/engine/mapcheck.rb`). Kopflos geprüft (`tools/issue_rules_test.cpp`:
    Wohlformung, Bereichsabdeckung, Gruppierung, Textmarker, Hinweis-Abdeckung).
  - ✅ **Backtrace-Fenster** für RGSS-Fehler: Strg+G in F11 liest die ganze
    Meldung jetzt mit `script_error_parse_backtrace` (portabel, alle Frames in
    Reihenfolge, je mit Methode aus `in '…'`). Eine einzelne Angabe springt
    direkt wie bisher; mehrere Frames öffnen das moduslose Fenster
    „Backtrace – Fehlerzeile wählen" (`script_backtrace_win.h`), das Script/
    Section/Zeile + Methode auflistet. Doppelklick oder „Springen" löst die
    Angabe auf (`script_error_resolve`), zeigt das Script und markiert die
    Zeile (`sc_show_script` + `sc_mark_error_line`). Kopflos geprüft
    (`tools/json_test.cpp`: Methodenname, Mehrframe-Reihenfolge, Section-
    Frames, Überspringen nicht brauchbarer Zeilen, Zeile 0).
  - ✅ **Log-Ansicht im Editor** (Ansicht-Menü „Log anzeigen..."): modusloser
    Dialog mit den letzten Logzeilen aus einem begrenzten Ringpuffer
    (`core/log_buffer.h`, 500 Zeilen, thread-sicher) und Schwere-Filter
    (Combo „Alle Zeilen / Warnungen + Fehler / Nur Fehler", Auswahl bleibt
    erhalten). „Aktualisieren" liest den Puffer neu, die neueste Zeile wird
    sichtbar gehalten, Kopfzeile zeigt „X von Y". `core/log.cpp` speist den
    Puffer bei jeder Zeile (`log_recent`/`log_buffer_size`/`log_clear_buffer`).
    Kopflos geprüft (`tools/log_buffer_test.cpp`: Kapazitätsgrenze, Filter,
    Reihenfolge, Schwere-Klemmen, clear).

**Dateien:** `editor_main.cpp` (`start_playtest`, `open_playtest_options`,
`playtest_proc`, Issues, `open_log_dialog`), `editor/playtest_options.h`,
`editor/playtest_layout.h`, `editor/playtest_dialog_win.h`,
`editor/playtest_win.h` (`playtest_command_options`), `core/win_project_cli.h`,
`editor/editor_settings.h`, `core/log.cpp` + `core/log_buffer.h`,
`game/engine/playtest.rb`, `game/main.rb`, `game/engine/issues.rb`,
`game/engine/mapcheck.rb`.

## B9. Übergreifende UX — Priorität: Hoch

- **DPI & Skalierung:** alle Dialoge nach `main_layout_scale`/`ui_px`, keine
  abgeschnittenen Controls bei 100/125/150/200 %; gemeinsame Dialograhmen
  (Mindestgröße, Scrollen, Fokus-Nachführung) — ✅ F2, F6, F7, F9, F11 und
  „Neue Karte" (F11 per Reflow statt Scrollleisten; alle portabel geprüft).
  Seit P1 3.2 zusätzlich ✅ Hilfe, Verlauf, Farben, Erststart und
  Playtest-Optionen: `WM_DPICHANGED`, Font-/Tooltip-DPI, Client→Außenmaß und
  einheitliche Knopfhöhe 28 (portabel in `dialog_layout_test` geprüft).
- **Undo/Redo durchgängig:** über Splats/Höhe/NPCs/Events/Befehle/Datenbank
  (Karte 50 Schritte); sichtbarer Verlauf, Strg+Z/Y überall.
  - ✅ **Sichtbarer Verlauf mit Namen** (Strg+Umschalt+H oder Ansicht →
    „Verlauf (Rückgängig)…"): jeder Schritt heißt jetzt Klartext („Boden
    gemalt", „Event angelegt", „Objekt mit Pfeiltaste verschoben" — 22
    Aufrufstellen benannt). Das Fenster zeigt oben, was Strg+Z als Nächstes
    zurücknimmt, darunter die wiederholbaren Schritte; Doppelklick oder
    „Bis hierhin rückgängig" führt genau so viele Schritte aus, wie die Zeile
    entfernt ist. Die Statuszeile nennt den Namen statt nur „Rückgängig".
    Ein Schnappschuss, der dem obersten gleicht, erzeugt keinen Schritt mehr
    (kein leeres Undo nach einem Klick ohne Wirkung). Portabel in
    `editor/undo_history.h`, geprüft in `tools/undo_history_test.cpp` (26).
  - ✅ Kartenbezogen vollständig (Splats, Höhe, Objekte, NPCs, Events, Seiten,
    Befehle, Karten-Eigenschaften) — der Schnappschuss ist die ganze Karte.
  - ✅ **Undo in F9 und F11** (Strg+Z / Strg+Y): die Datenbank sichert vor
    jeder Änderung, jedem Neu/Löschen/Kopieren und jedem „Anzahl ändern";
    der Script-Editor vor Neu/Löschen/Einfügen/Duplizieren/Verschieben.
    Der Schnappschuss der Datenbank hält auch die 999 Schalter- und
    Variablen-Namen, die erst beim Speichern ins JSON wandern
    (`editor/document_snapshot.h`: Hauptdokument + benannte Nebenteile,
    ohne sie ins JSON zu mischen). **In einem Eingabefeld bleibt Strg+Z das
    Undo des Feldes** — Tippen ist kein Dokument-Schritt; im Script-Editor
    gilt das für Code und Name. Geprüft in `tools/document_snapshot_test.cpp`
    (19, samt Vertrag gegen beide Quellen: jede ändernde Funktion muss einen
    Schnappschuss ablegen).
  - **Offen:** Undo über mehrere Dokumente hinweg (Karte + Datenbank in einem
    Schritt) gibt es nicht; jeder Bereich hat seinen eigenen Verlauf.
- **Benutzereinstellungen:** ✅ Layout, zuletzt geöffnetes Projekt (Verlauf mit
  8 Einträgen), Maßstab, Werkzeug und Raster persistieren (`editor_settings.json`,
  siehe B1).
  - ✅ **Farben** (Ansicht → „Farben..."): 14 Marker-Farben der 3D-Ansicht
    (NPC, Laufweg, Schild Pfosten/Tafel, Eventpunkt, Auswahlring, Spielerstart,
    Setz-Vorschau, Bodenpinsel, Radierer, Berg, Senke, Blockzone, Raster).
    Liste + Muster + Hex-Feld + Windows-Farbwähler, Zurücksetzen je Farbe und
    für alle. Das Fenster ist moduslos, die Änderung also **sofort im Bild**.
    Die Standardwerte sind genau die bisherigen Konstanten; gespeichert wird
    nur, was geändert ist (`colors` in `editor_settings.json`).
    `tools/editor_colors_test.cpp` (25) prüft das — und als Vertrag, dass
    jeder Farbplatz beim Zeichnen benutzt wird und keine alte Konstante mehr
    fest im Rendercode steht.
- ✅ **Tastenkürzel-Übersicht in F1:** F1 ist kein MessageBox-Klotz mehr,
  sondern ein modusloses Fenster mit zwei Reitern — „Bedienung" (der bisherige
  Text, jetzt scrollbar) und „Tastenkürzel" (45 Einträge in 7 Gruppen mit
  Suchfeld über Kürzel, Wirkung und Kontext). Umschalt+F1 öffnet direkt die
  Liste. Quelle ist `editor/shortcut_catalog.h`; `tools/shortcut_catalog_test.cpp`
  (21) prüft den Katalog **gegen editor_main.cpp**: jede genannte Menü-Kennung
  muss definiert und behandelt sein, und jede F-Taste, die der Editor
  auswertet, muss dokumentiert sein (mit Gegenprobe belegt).
- **Offen:** weitere XP-Kürzel, wo sie ohne Bruch der F-Belegung passen.
- **Hilfen:** ✅ F1 als Fenster mit Reitern und Suche (siehe oben).
  ✅ **Geführter Erststart** (Hilfe → „Erste Schritte...", öffnet sich beim
  Start von selbst): vier Schritte — Projekt anlegen, erste Karte, erstes
  Event, Playtest — mit Häkchen und je einem Knopf, der direkt zum passenden
  Dialog führt. Der Stand wird aus den **echten Daten** erkannt (Projekt da,
  Karte da, Event/NPC da), nicht aus Klicks; nur der Playtest wird gemerkt,
  weil ein Lauf keine Datei hinterlässt. „Nicht mehr von selbst anzeigen"
  stellt es ab; alles erledigt öffnet es ebenfalls nicht mehr. Portabel in
  `editor/first_run.h`, geprüft in `tools/first_run_test.cpp` (22).
  ✅ **Kontextsensitives F1** (B9, Teil 3): F1 erklärt das Fenster, das gerade
  vorne ist. Im Hauptfenster bleibt es beim Überblick („Bedienung"), in jedem
  Dialog springt es im neuen Reiter **„Dialoge"** auf den passenden Abschnitt.
  Hilfe → „Dialoge..." öffnet die Liste von Hand; Umschalt+F1 bleibt die
  Kürzel-Übersicht. Quelle ist `editor/help_context.h` (25 Abschnitte, einer je
  Fensterklasse). Auch in modalen Dialogen (F2, Neue Karte, F5,
  Playtest-Optionen, Grafik- und Asset-Browser) funktioniert F1: deren eigene
  Nachrichtenschleifen fragen `help_context_handle_f1` vor `IsDialogMessageW`.
  `tools/help_context_test.cpp` (22) prüft als Vertrag, dass
  **jede registrierte Fensterklasse** einen Abschnitt hat — nur Scroll-Panels,
  Zeilenrand und 3D-Ansicht sind ausgenommen.
- ✅ **Tooltips** (B9, Teil 3): **177 kurze Erklärungen** an Palette, Inspektor
  und Kartenbaum sowie in 24 Fenstern — F2, Neue Karte, F3, F5, F6, F7, F9,
  F11, Projekt, Sound, Probleme, Log, Playtest-Status und -Optionen,
  Befehlsauswahl und -Einstellungen, Grafik-/Asset-Browser, Script-Suche,
  Script-Fehler, Verlauf, Farben, Erste Schritte und Hilfe
  (`editor/tooltip_catalog.h`). Die Werkzeugleiste brachte ihre Texte schon mit.
  Ein Tooltip-Control je Fenster, `TTF_SUBCLASS` — keine Nachrichtenschleife
  muss etwas nachreichen. **Die Fensterklasse gehört zum Schlüssel:**
  Kennungen sind nur je Fenster eindeutig (8401 ist im Platzier-Dialog die Art,
  im Asset-Browser der Ordner). Der Katalog nennt zu jeder Kennung auch ihren
  Namen; `tools/tooltip_test.cpp` (19) prüft gegen die Quellen, dass jede
  Kennung mit genau diesem Wert definiert ist, jede Klasse registriert ist und
  jedes Fenster `tooltip_attach` aufruft.
- **Sprache:** durchgehend Deutsch, klare Begriffe (Ereignis/Schalter/Variable/
  Self-Switch wie XP), keine technischen Rohbegriffe in der Oberfläche.
- **Moderne Controls:** Manifest für aktuelle Windows-Optik (✅), konsistente
  Schriften/Abstände, Fokus-Rechtecke, Tastatur-Navigation in Listen.

**Dateien:** `main_layout.h`, `event_layout.h`, `RuneEditor.exe.manifest`,
`editor_main.cpp`, `document_store_win.h`; B9 neu: `editor/undo_history.h`,
`editor/undo_history_win.h`, `editor/shortcut_catalog.h`, `editor/help_text.h`,
`editor/help_dialog_win.h`, `editor/help_layout.h`; B9 Teil 2:
`editor/document_snapshot.h`, `editor/editor_colors.h`, `editor/colors_layout.h`,
`editor/colors_dialog_win.h`, `editor/first_run.h`, `editor/first_run_layout.h`,
`editor/first_run_dialog_win.h`, `editor/script_dialog_win.h`; B9 Teil 3:
`editor/tooltip_catalog.h`, `editor/tooltip_win.h`, `editor/help_context.h`;
Wächter gegen Windows-Build-Fehler: `tools/editor_linkage_test.cpp` (liest die
echte Übersetzungseinheit: Aufruf vor Deklaration, `static` nach `extern`).

**Was als Nächstes zu tun ist und was nicht getestet werden konnte**, steht in
[`HANDOFF_Naechste_KI.md`](HANDOFF_Naechste_KI.md). Die dort ursprünglich
genannten Funde (fehlendes `WM_DPICHANGED` in den neuen Fenstern, statische
Tooltip-Breite) sind mit P1 3.2 behoben; offen bleibt die Lücke im
Windows-UI-Smoke (er öffnet keinen B9-Dialog) und die Nachprüfliste für echtes
Windows. Eine schematische Bildvorschau liegt in
`docs/preview_dialogs_3_2.svg`; in diesem ZIP fehlt `.github/`, der neue Test
`dialog_layout_test` steht deshalb nur in `build.ps1`.

---

# Teil C — Grafikpaket (Renderer-Erweiterungen)

Vom Nutzer gewünschte Grafik-Features. Umsetzung als **opt-in** Post-Processing
und Shader-Erweiterungen im D3D11-Renderer (`src/gfx/renderer.*`); Standard
bleibt aus, damit das bisherige Bild unverändert bleibt. Portable Rechenlogik
(Einstellungen, Kurven, Shake) kommt in eigene Header und wird kopflos geprüft;
der D3D-Teil wird über den Windows-CI-Job verifiziert.

| # | Feature | Stand | Ansatz |
|---|---------|-------|--------|
| C1 | Skybox mit Rotation | ✅ umgesetzt | Himmel-Shader rotiert Blickstrahl (Euler); Rune::Gfx.sky_rotation = [pitch,yaw,roll] |
| C2 | Anti-Aliasing (SMAA) | ✅ umgesetzt | Echtes SMAA 1x (Jimenez-Referenz, 3 Pässe) mit eingebetteten Area-/Search-Lookup-Texturen; Intensität regelbar |
| C3 | Ambient Occlusion (umschaltbar) | ✅ umgesetzt | SSAO aus linearisierter Tiefe (Radius/Intensität/Bias/Reichweite), Toggle |
| C4 | Texture Filtering mit Levels | ✅ umgesetzt | Sampler point/bilinear/trilinear/anisotrop + GenerateMips; Rune::Gfx.texture_filter |
| C5 | Models und Scenery | ✅ umgesetzt | Portabler OBJ-Loader + Mesh-Instanzen (add_mesh/push_mesh); Rune::Gfx.parse_model/model/clear_models |
| C14 | 3D-Optimierung: Modell-Aufbereitung, LOD, Instanz-Zeichnen | ✅ umgesetzt | `gfx/model_optimize.h` + `gfx/draw_batch.h` (portabel, kopflos geprüft): Ursprung/Standfläche, Wunschhöhe, Verschweissen, Degenerate, Normalen, Vertex-Cluster-LOD, Sichtkegel-Test, Zeichenbündelung; Renderer: `DrawIndexedInstanced` (bis 64 gleiche Mesh+Textur), LOD-Umschaltung ab Distanz. Ruby: `Rune::Gfx.parse_model(text, lod_distance, opts)` |
| C6 | Reflections (z. B. Wasser) | ✅ umgesetzt | Echte planare Szenen-Reflexion (Spiegel-Target, Unterwasser-Clip) + Fresnel + Wellen; Himmel-Fallback am Bildschirmrand |
| C7 | Bloom | ✅ umgesetzt | Bright-Pass + Gauß-Blur (halbe Auflösung) + additive Komposition |
| C8 | Outline | ✅ umgesetzt | Tiefen-Kantenerkennung im Kompositions-Shader (Intensität/Schwelle/Breite) |
| C9 | Vignette | ✅ umgesetzt | Kompositions-Shader (Radius/Weichheit/Intensität) |
| C10 | Color Correction | ✅ umgesetzt | Helligkeit/Kontrast/Sättigung/Temperatur im Kompositions-Shader |
| C11 | Camera Shake (rotational + positional) | ✅ umgesetzt | Kamera Roll/Pitch/Yaw-Shake (`camera.*`), `Rune::Camera.shake_rotation`, ScreenFx `rotation:` |
| C12 | Depth of Field | ✅ umgesetzt | Gather-Unschärfe nach CoC aus Szene-Tiefe (Fokus/Bereich/Intensität) |
| C13 | Wolken | ✅ vorhanden | `world/sky_settings.h` + Himmel-Shader (Etappe 35); Ausbau geplant |

**Reihenfolge:** Post-Framework (C7/C9/C10 gemeinsam) ✅ → C11 ✅ → C1/C13 →
C4 → C2/C8/C12/C3 → C6 → C5. Jede Stufe eigener Commit + CI-Lauf.

**Post-Framework (umgesetzt):** `gfx/post_settings.h` (portable, geklemmt,
kopflos geprüft) + D3D-Teil in `renderer.cpp`. Opt-in: Standard alles aus =
bisheriges Bild. Bei aktivem Effekt wird die Szene in ein HDR-Ziel
(R16G16B16A16_FLOAT) gerendert, Bloom auf halber Auflösung (Bright-Pass +
separabler Gauß), dann Komposition (Bloom addieren, Color Correction,
Vignette) auf den Backbuffer; UI bleibt darüber. Ruby: `Rune::Gfx.post =
{ bloom: true, bloom_intensity: 0.8, vignette: true, color: true,
saturation: 1.2, ... }`, `nil` schaltet ab, `Rune::Gfx.post` liest.

**C14 (3D-Optimierung, umgesetzt):** Die Karte bestand aus Boxen plus je
Modell einem eigenen Zeichenaufruf; mitgelieferte Modelle kamen mit beliebigem
Ursprung, doppelten Vertices und ohne LOD. Jetzt gilt für jedes Modell dieselbe
Aufbereitung (`src/gfx/model_optimize.h`, Win32-frei und kopflos getestet in
`tools/model_optimize_test.cpp`, 48 Prüfungen):

* **Ursprung/Standfläche** — `model_move_to_origin` legt das Modell auf
  Min-Y = 0 und zentriert XZ; ein optionaler `pivot` (Drehpunkt aus dem
  Modellierer, z. B. Türangel) wird vorher abgezogen.
* **Wunschhöhe** — `model_fit_height` skaliert auf eine Höhe in Metern
  (Wunschmaß aus der Karte, nicht Modellierer-Einheiten).
* **Verschweissen** — `model_weld_vertices` fasst identische Vertices zusammen
  (Position, Normale, UV, Farbe müssen übereinstimmen — harte Kanten bleiben).
* **Degenerate** — `model_drop_degenerate` entfernt Dreiecke mit doppelten oder
  unbenutzten Indizes. Diese Prüfung sitzt bewusst **auch im LOD-Pfad**: eine
  LOD-Stufe, die nur noch entartete Dreiecke hat, zeigt nichts und wird
  verworfen, statt ein Objekt unsichtbar zu machen.
* **Normalen** — flächengewichtet, wenn die Datei keine mitbringt.
* **LOD** — `model_cluster_lod` (Vertex-Cluster über ein Zellgitter) als
  grobe Fernstufe; zu grob ausgefallene Stufen werden verworfen (lieber keine
  Stufe als ein verschwindendes Objekt).
* **Sichtbarkeit** — `model_sphere_in_view` prüft die Objektkugel konservativ
  gegen die Sichtpyramide (`model_cmd_radius` = halbe Raumdiagonale).
* **Zeichenbündel** — `model_draw_command_batches` /
  `model_mesh_instance_batches` sortieren nach Textur + Blend + Tiefe bzw. bei
  Meshes **Mesh zuerst** (dort ist der Vertexbuffer der teure Wechsel, nicht
  die Textur), damit der Renderer `DrawIndexedInstanced` je Gruppe nutzen kann.

Ruby-Seite (`src/ruby/vm.cpp`): `Rune::Gfx.parse_model(text)` bleibt wie bisher
(Mesh-ID). Zusatzargumente: `parse_model(text, lod_distance)` und
`parse_model(text, lod_distance, opts)` mit `:origin`, `:weld`, `:normals`,
`:pivot`, `:fit_height`, `:lod_cell`. Das Hauptmodell und die LOD-Stufe laufen
über denselben Aufbereitungspfad (`Renderer::add_model`), damit beim
Umschalten kein anderes Beleuchtungsbild entsteht. Der Einzelpfad bleibt als
Rückfall, wenn der Instanz-Shader auf der Ziel-GPU/WARP nicht angelegt werden
kann. Zähler `instanced_draws`/`lod_draws`/`culled_draws` machen die
Optimierung in Log und Debug-Anzeige sichtbar.

**Noch offen (Backlog):** Modell-Caching über Kartengrenzen (`clear_meshes`
wirft heute alles weg), automatische LOD-Distanz aus Modellgröße und
Bildschirmhöhe, Occlusion-Culling.

## Startzeit (Etappe B-Start, umgesetzt)

Der Start der Engine war von zwei Ruby-Schleifen dominiert, nicht vom Laden
der Daten: `scripts.json` (550 KB) wird zwar mehrfach gelesen, kostet aber nur
wenige Millisekunden. Teuer war die **sampleweise Erzeugung** der prozeduralen
Klänge und Texturen in `game/engine/sounds.rb` / `textures.rb` - sie lief beim
Boot (07) und noch einmal beim ersten Titelaufbau.

| Posten | vorher | nachher | wie |
|---|---|---|---|
| `Sounds.register_all` | ~1 000 ms | ~700 ms (einmal je Prozess) | Musik blockweise je Akkord statt Schleife über alle Abtastwerte; `while`/lokale Variablen in `ton`/`rauschen`/`mix`/`to_bytes`; Merker `@registered` |
| `Textures.register_all` | ~250 ms | ~230 ms (einmal je Prozess) | Zeilenpuffer + ein `pack` je Bildzeile statt 16 384 Einzel-Bytes; Merker `@built` |
| Titel erneut betreten (F5/Titel) | ~230 ms | ~18 ms | beide Merker - der Titel ruft `register_all` bei jedem Besuch |
| **Kaltstart bis Titel** | **~2 700 ms** | **~1 600 ms** | ruby.wasm, gleiche Attrappen, gleiche Eingaben |

Beides ist **byte-identisch** zum alten Ergebnis: `tools/texture_gen_test.rb`
rechnet alle acht Texturen und die 8-s-Musik gegen eine unabhängige
Referenzimplementierung des alten Wegs und vergleicht Byte für Byte
(Gegenprobe: verändertes Byte, verschobene Länge, vertauschte Textur müssen
auffallen). `tools/sound_test.rb` prüft zusätzlich Dauer/Pegel, den
Determinismus beim Neu-Rechnen (`Sounds.forget_registered!`) und dass ein
zweiter Aufruf nichts mehr tut.

Bewusst offen (Backlog): Die Erzeugung selbst könnte komplett nach C++
wandern (Sinus/Tiefpass in `src/core`), dann verschwindet auch der
verbleibende Sekundenbruchteil. `scripts.json` bekommt einen gemeinsamen
Cache, sobald ein Profil zeigt, dass er zählt - heute sind es ~7 ms.

## Karten-Optik „look" (Etappe B-Optik, umgesetzt)

Die 3D-Karte kann seit dieser Etappe ihr **Bild** selbst beschreiben - ohne
eigenen Shader und ohne Script. Ein optionaler Block in der Kartendatei
schaltet die vorhandene Post-Kette (`gfx/post_settings.h`) ein:

```json
"look": { "preset": "lebendig", "bloom": 0.7, "saturation": 1.2 }
```

* **Ohne `look`** bleibt das Bild exakt wie bisher (Kette aus) - alte Karten,
  der Editor und der nackte Engine-Start sind nicht betroffen.
* **Presets** (reine Daten in `game/engine/map_look.rb`): `natuerlich`,
  `lebendig`, `warm`, `kalt`, `nacht`, `traum`, `film` sowie `aus`/`keine`.
  Einzelne Felder überschreiben das Preset: `bloom`, `vignette`, `saturation`,
  `contrast`, `brightness`, `temperature`, `dof` (Zahlen, geklemmt) und
  `smaa`, `ao`, `outline` (Schalter). Unbekannte Felder, falsche Typen und
  nicht-endliche Zahlen werden zu **Warnungen** (Log + MapCheck), nie zu einem
  Abbruch.
* **Abschaltbar**: Menü → „Bild-Effekte an/aus" (`Game.toggle_look!`); die
  Wahl steht als `look_off` in `system.json` und überlebt F5/Neustart. Damit
  kann ein schwacher Rechner die Effekte dauerhaft aus lassen.
* **Editor-F2** hat dafür bewusst kein Feld, **behält den Block aber** beim
  Speichern - maschinell bewacht von `tools/editor_workflow_test.cpp`
  (inkl. Gegenprobe: absichtliches Entfernen muss auffallen) und
  `tools/sync_test.rb`.
* **MapCheck** prüft den Block über denselben Feldkatalog (`MapLook::FELDER`),
  den die Laufzeit benutzt - kein zweiter Katalog.
* **Demo**: `projekte/dorf` trägt `{"preset": "lebendig"}` auf `dorf` und
  `welt01`, damit der Unterschied beim F4-Playtest sofort sichtbar ist.

Tests: `tools/map_look_test.rb` (Vertrag, Presets, Klemmen, Warnungen,
Anwendung auf `Rune::Gfx.post` mit Attrappe), `tools/sync_test.rb`
(Editor-Erhalt + eine Quelle), `tools/editor_workflow_test.cpp` (F2).
Noch offen: eigenes Formularfeld in F2 (Preset-Auswahl) und Karten-Vorschau
im Editor; siehe Backlog.

# Prioritäten-Vorschlag (Reihenfolge)

**Zuerst (Hoch, großer Hebel) — Zielarchitektur A0 verwirklichen:**
1. ✅ A1 `$data_*` vervollständigen + `RPG::*`-Adapter (S3) — Fundament für die
   Defaultscripts (umgesetzt: `rgss_data.rb`, XP-Arrays, Name↔Index-Brücke).
2. ✅ A3 RGSS-Grafik als echte C++-Bindung (Bitmap/Sprite/Window, S4/S7) +
   Tone/Rect/Font (`Color`/`Table` aus A1) — die Default-`Window_*`/`Sprite_*`
   laufen (umgesetzt: `graphics.rb` Neuschreibung, `rgss_font.rb`).
3. A8 Boot-Umstellung: Defaultscripts als echtes Spielsystem (B-1…B-5),
   beginnend mit `Game_*` (005–022) und `Interpreter 1–7`; Engine-Module
   werden zur 3D-Anbindung. **Das ist der zentrale Wechsel weg vom
   vorinstallierten Eigencode.**
4. A5/A6 als Default-`Scene_*`/`Game_Battler`/`Scene_Battle` (Equip/Item/Status/
   Shop/Name/End/Debug, Guard, KI, Elemente, Animationen) — sichtbares Spielgefühl.
5. B1/B2/B9 Editor-Layout, Werkzeuge, DPI/Undo/Einstellungen — tägliche DX;
   B4/B5 grafische Befehls-/Datenbank-Bedienung.

**Danach (Mittel):** restliche XP-Stufen (S8), B3 Kartenbaum, B7
Tileset/Asset-Browser, B8 Playtest-/Diagnose-Ausbau, A9 Dateischutz.
(A2 `$game_*`, A4 Graphics/Input/Audio, A7 Befehls-Restlücken und B6
Syntaxfarben sind umgesetzt.)

**Bewusst zurückgestellt:** echte 2D-Tilemap/Plane (A10 — 3D-Adapter genügt),
Marshal-Savegames (JSON bleibt), Hardware-GPU-/DPI-Live-Tests (bleiben manuell).

# Leitplanken

- **Eine Quelle der Wahrheit:** neue Befehle zuerst in `docs/befehle.json`, dann
  synchron in `MapCheck::CMD_TYPES`, `EvType`/`EV_TYPES`, `ISSUE_CMD_TYPES`,
  `interpreter.rb`, `cmd_map` (`tools/befehle_test.rb`/`sync_test.rb` prüfen).
- **Datentreue:** unveränderte JSON-Felder nie zurückschreiben; LF/2-Spaces;
  alte Karten/Befehle/Spielstände dürfen nicht brechen.
- **Tests je Schritt:** kopflose Ruby-/C++-Tests + Windows-Crosskompilierung;
  CI-Grün ersetzt keinen interaktiven Windows-/DPI-/Hardware-GPU-Test.
- **RGSS-Defaultscripts als Basis:** Die Spiellogik kommt aus den Defaultscripts
  (`XP-Defaultscript/`) und wird nur für 3D umgeschrieben — **kein paralleler
  vorinstallierter Eigencode**, der sie ersetzt. C++ liefert das 3D-/RGSS-
  Backend; alles Ingame-System bleibt im Script-Editor (F11) änderbar.
