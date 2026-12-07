#encoding: utf-8
# ============================================================================
#  Backend-Klassifikation (ROADMAP A8 / Schritt B-5, Zielarchitektur A0).
#
#  Nach B-1…B-4 tragen die XP-Defaultscripts die Spiellogik (Game_* 005-022,
#  Interpreter 063-069, Scene_* 070-088). Die Engine-Module (game/engine/*.rb)
#  sind ein Übergangsgerüst und werden hier klar nach ihrer Rolle markiert:
#
#    :backend    3D-/RGSS-Anbindung oder Zustands-/Datendienst, den die
#                XP-Scripts nutzen (Rune::Gfx/Player/Physics, GameState,
#                Database, RGSS-Primitive, Loader/Brücken). Bleibt dauerhaft
#                und wandert perspektivisch in die C++-Bindung.
#    :uebergang  Spiellogik, die das gleichnamige XP-Defaultscript trägt.
#                Bleibt als Boot-/Engine-Fallback erhalten (z. B. nacktes
#                game/ ohne scripts.json, runtime_boot_test) und wird mit
#                A5/A6 bzw. dem Ausbau der XP-Brücken abgelöst.
#
#  Die Klassifikation ist bewusst eine Quelle der Wahrheit für Architektur-
#  Tests und Doku - sie lädt nichts und verändert kein Laufzeitverhalten.
#  Kopflos testbar: ruby -I game/engine tools/backend_test.rb
# ============================================================================

module Backend
  # Rolle je Engine-Modul (Dateiname ohne .rb). boot/xp_manifest/backend
  # selbst sind ausgenommen (Loader bzw. reine Analyse).
  ROLLEN = {
    # ---- Backend: 3D-/RGSS-Primitive, Zustand, Daten, Loader/Brücken ----
    'animations'        => :backend, # B5: F9-Animationsdaten -> Partikeleffekt
    'audio_files'       => :backend, # WAV-Dateien für Audio.bgm/se
    'data'              => :backend, # Database (JSON-Quelle)
    'fade'              => :backend, # Bildschirm-Blende (Rune::Gfx)
    'graphics'          => :backend, # RGSS-Grafik: Bitmap/Sprite/Window/Viewport
    'image_loader'      => :backend, # Bild-Lader (ROOT-relativ)
    'issues'            => :backend, # Issue-Backlog (Diagnose)
    'map_audio'         => :backend, # Karten-BGM/BGS
    'map_effects'       => :backend, # Karten-/Bildschirm-Effekte -> 3D
    'map_objects'       => :backend, # Karten-Objekte -> 3D-Knoten
    'mapcheck'          => :backend, # Karten-Daten prüfen (Editor-Regeln)
    'map_look'          => :backend, # B-Optik: "look" der Karte -> Post-Kette
    'mover'             => :backend, # Bewegungsrouten -> 3D
    'node'              => :backend, # Szenengraph-Knoten (3D)
    'party'             => :backend, # Party-Zustand; XP Game_Party delegiert hierher
    'passage'           => :backend, # Passierbarkeit -> 3D/Physik
    'pick'              => :backend, # Picking -> 3D
    'pictures'          => :backend, # Bilder -> 3D
    'prefabs'           => :backend, # Prefabs -> 3D
    'project'           => :backend, # Projekt-Verwaltung (Dateien)
    'rgss'              => :backend, # $game_*-Wrapper, Graphics/Input/Audio, load_data
    'rgss_data'         => :backend, # RPG::*-Adapter (JSON -> XP-Datenmodell)
    'rgss_figure'       => :backend, # B-6: Figur (Tempo/Richtung) aus RGSS -> Rune::Player
    'rgss_font'         => :backend, # eingebaute Pixelschrift
    'rpg'               => :backend, # modulare RPG-Datenbank
    'save_state'        => :backend, # A9: RGSS-Anteil im Spielstand (JSON statt Marshal)
    'scene'             => :backend, # 3D-Szenengraph (Wurzelknoten)
    'screen_fx'         => :backend, # Bildschirm-Effekte (Flash/Shake)
    'scripts'           => :backend, # Script-Lader + Main-Fiber (089)
    'sounds'            => :backend, # prozedurale Sounds
    'state'             => :backend, # GameState (Schalter/Variablen/Self-Switches)
    'system_settings'   => :backend, # B5: F9-Systemdaten -> Startparty/Ton
    'playtest'          => :backend, # B8: Editor-Startoptionen (ENV) -> Spielstart
    'terrain_api'       => :backend, # Terrain-API (3D)
    'textures'          => :backend, # Textur-Verwaltung
    'tilesets'          => :backend, # B5: F9-Bodenvorlagen -> Terrain
    'ui'                => :backend, # UI-Zeichnen -> Rune::Gfx
    'vec3'              => :backend, # B3D: 3D-Mathematik (Vektoren/Rotationen)
    'weather'           => :backend, # 3D-Wetter
    'xp_boot'           => :backend, # XP-Game_*-Loader + 3D-Brücken (B-1)
    'xp_command_bridge' => :backend, # JSON->RGSS-Brücke + Registry (B-2)
    'xp_ingame_bridge'  => :backend, # B-6: Game_Player/Scene_Map -> Engine-Physik
    'xp_interpreter'    => :backend, # XP::Interpreter-Lader (B-2)
    'xp_menu_bridge'    => :backend, # B-6: Menue/Speichern/Laden aus XP-Fenstern
    'xp_scenes'         => :backend, # XP::Scene_*-Lader + XPSceneBridge (B-3)

    'combat'            => :backend, # A6: XP-Kampfmathematik (Ränge/Treffer/Streuung)
    'characters'        => :backend, # A7: Figur-Adresse (Spieler/Event) -> 3D-Position
    'operands'          => :backend, # A7: Spielwerte als Operand (XP 122)
    'enemy_ai'          => :backend, # A6: Gegner-Aktionstabelle (Bedingungen/Rang)

    # ---- Übergangsgerüst: Spiellogik, die das XP-Defaultscript trägt ----
    'battle'            => :uebergang, # Kampf-Simulation -> XP Scene_Battle (081-084)
    'scene_selectable'  => :uebergang, # A5: Menü-Szenen-Basis -> XP Window_Selectable
    'scene_item'        => :uebergang, # A5: Scene_Item -> XP 045-047
    'scene_skill'       => :uebergang, # A5: Scene_Skill -> XP 048-051
    'scene_status'      => :uebergang, # A5: Scene_Status -> XP 056-058
    'scene_equip'       => :uebergang, # A5: Scene_Equip -> XP 052-055
    'scene_menu'        => :uebergang, # A5: Scene_Menu -> XP 040-044
    'scene_shop'        => :uebergang, # A5: Scene_Shop -> XP 063-066
    'scene_name'        => :uebergang, # A5: Scene_Name -> XP 059-062
    'scene_end'         => :uebergang, # A5: Scene_End -> XP 088
    'scene_debug'       => :uebergang, # A5: Scene_Debug - Rune3D-Entwicklungshilfe
    'common_events'     => :uebergang, # gemeinsame Events -> XP Game_CommonEvent (021)
    'effects'           => :uebergang, # Effekt-Befehle -> XP-Interpreter
    'event'             => :uebergang, # Event -> XP Game_Event (017)
    'event_runtime'     => :uebergang, # 30 XP-Befehle -> XP::Interpreter (063-069)
    'interpreter'       => :uebergang, # JSON-Interpreter -> XP::Interpreter (B-2-Brücke)
    'message_window'    => :uebergang, # Textfenster-Fluss -> XP Window_Message (054)
    'name_input'        => :uebergang, # Namenseingabe -> XP Scene_Name (086)
    'npc'               => :uebergang, # NPC-Logik -> XP Game_Event (017)
    'scene_base'        => :uebergang, # Szenen-Basis -> XP Scene_* (070-088)
    'scene_file'        => :uebergang, # Ladeschirm -> XP Scene_File/Save/Load (077-079)
    'scene_gameover'    => :uebergang, # Gameover -> XP Scene_Gameover (087)
    'scene_map'         => :uebergang, # Karten-Szene -> XP Scene_Map (071)
    'scene_title'       => :uebergang, # Titel -> XP Scene_Title (070)
    'shop'              => :uebergang, # Laden -> XP Scene_Shop (085)
    'temp_actions'      => :uebergang  # $game_temp-Aufträge -> XP-Szenenaufruf
  }.freeze

  # Module, die nicht klassifiziert werden (Loader/Analyse, kein Spielcode).
  AUSGENOMMEN = %w[boot xp_manifest backend].freeze

  module_function

  def role(name) = ROLLEN[name.to_s]
  def backend?(name) = role(name) == :backend
  def uebergang?(name) = role(name) == :uebergang

  def backend_modules = ROLLEN.select { |_, r| r == :backend }.keys.sort
  def uebergang_modules = ROLLEN.select { |_, r| r == :uebergang }.keys.sort

  # Kurzer Architektur-Bericht (für Doku/Diagnose).
  def bericht
    "Backend: #{backend_modules.size} Module (3D-/RGSS-Anbindung), " \
      "Übergangsgerüst: #{uebergang_modules.size} Module (Spiellogik im XP-Defaultscript)"
  end
end