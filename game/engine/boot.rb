#encoding: utf-8
# Rune3D - Bootstrap. Wird einmal beim Start geladen, danach nur noch main.rb (F5).

module Rune
  # Winkel-Helfer: die Engine rechnet in Radiant, Skripte dürfen Grad benutzen.
  DEG2RAD = Math::PI / 180.0

  def self.rad(degrees)
    degrees * DEG2RAD
  end

  # Wird jeden Frame von der Engine aufgerufen (C++ -> Ruby).
  def self.tick(dt)
    Game.update(dt) if Game.respond_to?(:update)
    # Etappe 39: ein Resume pro Frame für 089 - Main aus scripts.json.
    Scripts.tick_main if defined?(Scripts) && Scripts.respond_to?(:tick_main)
    Game.draw       if Game.respond_to?(:draw)
  end

end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))

require 'terrain_api'
require 'playtest'  # B8: Editor-Startoptionen (ENV); liest erst Game.setup
require 'vec3'      # B3D: 3D-Mathematik vor dem Szenengraph (Node nutzt sie)
require 'node'
require 'scene'
require 'ui'
require 'data'
require 'rpg'       # Etappe 40: modulare RPG-Datenbank (eigene Schicht, additiv)
require 'state'
require 'save_state' # A9: RGSS-Anteil im Spielstand ($game_system/Screen/Bilder)
require 'issues'
require 'mapcheck'   # Etappe 19a: Karten-Daten prüfen (Regeln wie im Editor)
require 'map_look'   # B-Optik: "look" der Karte -> Post-Kette (Bloom/Vignette/...)
require 'passage'    # Etappe 19k.3: Passierbarkeit (Block-Zonen + Hindernisse)
require 'characters' # A7: Spieler/Event/Figur als gemeinsame Adresse (XP 111/122/202)
require 'operands'   # A7: Helden-/Gegner-/Figurwerte als Operand (XP 122)
require 'party'
require 'shop'       # Etappe 20e: Laden (XP 302)
require 'name_input' # Etappe 20e: Namenseingabe (XP 303)
require 'screen_fx'
require 'image_loader'
# Etappe 20f: Bildschirm-Effekte (Ton/Blitz/Wackeln 223-225) und Bilder (231-235)
require 'pictures'
require 'audio_files'   # Etappe 21: WAV-Dateien für Audio.bgm/se
require 'map_audio'     # Etappe 21: Karten-BGM/BGS (braucht audio_files)
require 'animations' # B5: F9-Register Animationen als Effektbeschreibung
require 'system_settings' # B5: F9-Register System (Startparty, Musik, Klänge)
require 'tilesets'   # B5: F9-Register Tilesets als Boden-Vorlage
require 'combat'     # A6: XP-Kampfmathematik (Elemente/Ränge/Treffer/Streuung)
require 'enemy_ai'   # A6: Gegner-Aktionstabelle (XP RPG::Enemy::Action)
require 'battle'     # Etappe 19i: Kampf-Grundgerüst (XP Scene_Battle)
require 'event'
require 'npc'
require 'mover'      # Etappe 19g: Bewegungsrouten (XP Move Routes)
require 'effects'
require 'weather'
require 'fade'        # Etappe 19d: Bildschirm ein-/ausblenden (XP-Feature)
require 'message_window' # Etappe 20c: Fenster-Optionen (XP 104)
require 'map_effects'    # Etappe 48: Karten-/Bildschirm-Effekte (XP 203-221)
require 'common_events'  # Etappe 20c: Gemeinsame Events (XP 117)
require 'temp_actions'   # Etappe 20d: $game_temp-Aufträge (LOGIK E.3)
require 'event_runtime'  # Etappe 48: die 30 neuen XP-Befehle (Registry-Brücke)
require 'interpreter'
require 'scripts'
require 'rgss_data'  # A1/S3: RPG::*-Datenmodell + Table/Color + JSON->XP-Adapter
require 'rgss'       # Etappe 19e: RPG-Maker-XP-Schicht ($game_*, Graphics, ...)
require 'rgss_font'  # A3: eingebaute Pixelschrift für Bitmap#draw_text/text_size
require 'graphics'   # A3: echte RGSS-Grafik (Bitmap/Sprite/Window/Viewport/Font)
require 'backend'    # A8/B-5: Backend-Klassifikation der Engine-Module (A0)
require 'xp_boot'    # A8/B-1: XP-Game_*-Defaultscripts (005-022) + 3D-Brücken
require 'xp_interpreter' # A8/B-2: XP::Interpreter (063-069) als RGSS-Befehlsausführung
require 'xp_command_bridge' # A8/B-2: JSON->RGSS-Brücke zur XP-Befehlsausführung
require 'xp_scenes'  # A8/B-3: XP::Scene_* (023-062 + 070-088) + XPSceneBridge
require 'rgss_figure' # Ingame-RGSS: Tempo/Richtung/Koerper einer Figur
require 'xp_ingame_bridge' # Ingame-RGSS: Game_Player faehrt die Engine-Physik
require 'xp_menu_bridge'   # Ingame-RGSS: Menue/Speichern/Laden aus XP-Fenstern
require 'pick'
require 'prefabs'
require 'map_objects'
require 'textures'
require 'sounds'
require 'project'
require 'scene_base'    # Szenen-Basis (Scene_Base) für Titel & Ladeschirm
require 'scene_map'     # Etappe 39: XP-Hauptschleife im Spiel
require 'scene_title'   # AB: Startbildschirm Scene_Title statt Launcher
require 'scene_file'    # AB: Scene_File (Continue -> Slot-Wähler + Vorschau)
require 'scene_gameover' # Z4-K: Game-Over-Bildschirm (Taste -> Titel)
require 'scene_selectable' # A5: Basis der Menü-Szenen (Listenführung/Welt.pause)
require 'scene_item'    # A5: Scene_Item - Gegenstände außerhalb des Kampfes
require 'scene_skill'   # A5: Scene_Skill - Fertigkeiten im Menü (Heilung)
require 'scene_status'  # A5: Scene_Status - Detailwerte/EXP-Balken/Gesicht
require 'scene_equip'   # A5: Scene_Equip - Ausrüstung anlegen/wechseln
require 'scene_menu'    # A5: Scene_Menu - Hauptmenü mit @@menu_index
require 'scene_shop'    # A5: Scene_Shop - Laden als Szene (Rechenarbeit in shop.rb)
require 'scene_name'    # A5: Scene_Name - Zeichenraster mit Umlauten
require 'scene_end'     # A5: Scene_End - Abspann/Ende-Dialog
require 'scene_debug'   # A5: Scene_Debug - Schalter/Variablen/Items testen

Rune::Log.info("Bootstrap fertig, lade game/main.rb")
load File.join(Rune::ROOT, 'game', 'main.rb')
