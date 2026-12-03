#encoding: utf-8
# ============================================================================
#  RGSS-Kompatibilitätsschicht (Etappe 19e).
#
#  Vorbild ist das Ruby Game Scripting System von RPG Maker XP (RGSS1):
#  Spieler sollen die Engine später wie dort mit eigenen Ruby-Scripts
#  anpassen können (Script-Editor, F11). Diese Schicht legt die bekannten
#  Namen über die Rune3D-Engine:
#
#    $game_system, $game_switches, $game_variables, $game_self_switches,
#    $game_party, $game_player, $game_map, $game_screen
#    Graphics (fadeout/fadein/brightness/freeze/transition)
#    Input    (trigger?/press?/repeat?/dir4, Konstanten A..F9 wie RGSS1)
#    Audio    (bgm_play/bgm_stop/se_play/me_play/bgs_*)
#    load_data / save_data
#
#  Bewusste Abweichungen (3D-Engine, JSON statt rxdata):
#    - Daten sind JSON: load_data/save_data schreiben/lesen JSON, nicht
#      Marshal; Dateinamen bleiben frei wählbar.
#    - Schalter/Variablen/Items/Events haben NAMEN (Strings) statt fester
#      Integer-IDs. Integer-Argumente werden per to_s übernommen - Scripts
#      können beide Formen nutzen, $game_self_switches versteht zusätzlich
#      das XP-Schlüsselformat [karte, event_id, buchstabe].
#    - Graphics.freeze/transition blenden echt über (A8/S5): freeze nimmt
#      einen C++-Frame-Snapshot (Rune::Gfx.freeze_frame), transition mischt
#      ihn über `frames` Frames aus. Kopflos bleiben beide Zustandsmerker.
#      Den Frame-Takt gibt die Engine vor (Rune.tick), nicht das Script.
#    - Audio-Pitch wird ignoriert (prozedurale Sounds kennen keine Tonhöhe),
#      Lautstärke ist wie bei RGSS 0..100.
#
#  Etappe 19h (RGSS-Vertiefung) ergänzt:
#    - $game_temp (message_text, common_event_id, player_passable? ...)
#    - $data_actors/$data_items/$data_weapons/$data_armors/$data_system aus
#      database.json/system.json (Hashes mit String-Schlüsseln statt XP-
#      Integer-Indizes; $data_weapons/$data_armors sind leer - Datenbank
#      kennt noch keine Waffen/Rüstungen, Backlog).
#    - $scene + Graphics.scene_update (Scripts dürfen eigene Szenen stellen;
#      die Engine-Schleife ersetzt das NICHT - Scene#main läuft pro Frame).
#    - Sprite/Window/Viewport/Bitmap in game/engine/graphics.rb.
#    - $game_player.passable? echt: Kartengrenzen + Geländestufe (Objekt-
#      Kollision bleibt Backlog, es gibt keine blocked?-Abfrage).
#
#  Initialisierung: RGSS.setup wird aus Game.setup aufgerufen (und bei F5).
#  Vor dem ersten setup sind die $game_*-Globalen nil; Engine-Code prüft das.
#
#  Kopflos testbar: ruby -I game/engine tools/rgss_test.rb
# ============================================================================

require 'json'
require 'passage'   # Etappe 19k.3: Block-Zonen + Hindernisse (eine Quelle)
require 'rgss_data' # A1/S3: RPG::*-Datenmodell + Table/Color + JSON->XP-Adapter
require 'rgss_compat' # A8/3.9: Ruby-1.8-Idiome + print/p als Meldungsfenster (RGSS1)
require 'xp_boot'   # A8/B-1: XP-Game_*-Defaultscripts laden + 3D-Brücken
require 'xp_command_bridge' # A8/B-2: JSON->RGSS-Brücke (Name<->ID-Registry)

# A8/B-5 (Backend-Klassifikation, siehe backend.rb): Diese Schicht ist
# BACKEND - die RGSS-Laufzeit (Graphics/Input/Audio, $game_*-Anbindung,
# load_data/RPG::*), die die XP-Defaultscripts nutzen. Die live an GameState
# gekoppelten Wrapper (GameTemp/System/Switches/Variables/SelfSwitches) sind
# der Zustand-Backend-Ersatz für XPs reine Speicher-Arrays (000-004). Die
# Klassen GameParty/GamePlayer/GameMap/GameScreen unten sind der BOOT-FALLBACK
# für ein nacktes game/ ohne XP-Scripts (runtime_boot_test); im gepackten Spiel
# tragen die XP-Game_*-Defaultscripts (B-1) und diese Wrapper bleiben ungenutzt.
module RGSS
  VERSION = 'RGSS1-kompatibel (Rune3D 0.8)'.freeze

  # ------------------------------------------------------------ $game_system

  # System-Schalter, die die Engine beachtet: Menü (Esc) und Speichern lassen
  # sich aus Scripts heraus sperren, wie bei XP.
  # Nach XP-Defaultscript/001 - Game_System.rb: Timer, Audio-Delegation
  # (Rune3D-Audio-Objekte sind Hashes {'name','volume','pitch'} statt
  # RPG::BGM), Message-Optionen und Save-Zähler. update(dt) tickt den Timer
  # und wird von Game.update gerufen.
  class GameSystem
    attr_accessor :menu_disabled, :save_disabled, :encounter_disabled
    attr_accessor :timer, :timer_working
    attr_accessor :message_position, :message_frame, :save_count
    attr_accessor :windowskin_name, :battle_bgm, :battle_end_me
    attr_accessor :menu_bgm

    def initialize
      @menu_disabled      = false
      @save_disabled      = false
      @encounter_disabled = false
      @timer              = 0
      @timer_working      = false
      @message_position   = 2     # XP-Default: unten
      @message_frame      = 1     # XP-Default: Rahmen an
      @save_count         = 0
      @windowskin_name    = 'Default'
      @battle_bgm         = { 'name' => '', 'volume' => 100, 'pitch' => 100 }
      @battle_end_me      = { 'name' => '', 'volume' => 100, 'pitch' => 100 }
      @menu_bgm           = { 'name' => '', 'volume' => 100, 'pitch' => 100 }
      # Etappe 22 (T2): fluechtig wie in XP - Speicherstand enthaelt sie nicht.
      @playing_bgm        = nil
      @playing_bgs        = nil
      @memorized_bgm      = nil
      @memorized_bgs      = nil
    end

    # A8/B-3: XP-Game_System führt den Karten- und Kampf-Interpreter
    # (attr_reader map_interpreter/battle_interpreter). Die XP-Szenen rufen
    # $game_system.map_interpreter.update auf. Lazy, damit XP::Interpreter
    # (B-2) beim ersten Zugriff bereit ist. main=false als sicherer Übergang:
    # die Engine fährt Map-Events weiter über Game.update; der XP-Interpreter
    # übernimmt sie mit der vollen Game_Event-Brücke (B-3/A5).
    # S7: EIN Karten-Interpreter. Solange die Engine ihn fährt (Game.update),
    # ist das derselbe, den Game.interpreter liefert - sonst sähe XP
    # Scene_Map#update mit `map_interpreter.running?` einen leeren zweiten
    # Interpreter und könnte eine Begegnung mitten in einem laufenden Event
    # auslösen. Interpreter#update ist für den XP-Aufruf ohne dt pro Frame
    # idempotent, die Karte wird also nicht doppelt gefahren.
    def map_interpreter
      engine = defined?(::Game) && ::Game.respond_to?(:interpreter) ? ::Game.interpreter : nil
      return engine if engine

      @map_interpreter ||= neuer_interpreter
    end

    def battle_interpreter
      @battle_interpreter ||= neuer_interpreter
    end

    def neuer_interpreter
      if defined?(XP) && XP.const_defined?(:Interpreter)
        XP::Interpreter.new(0, false)
      else
        Interpreter.new
      end
    end

    # Timer in Frames (XP zählt 60er-Frames); Rune3D tickt in Sekunden.
    # A8/B-3: XP-Szenen rufen update OHNE dt auf (ein Frame pro Tick) - dann
    # wird ein Frame (1/frame_rate s) angenommen. Die Engine übergibt dt.
    def update(dt = nil)
      return unless @timer_working

      dt = 1.0 / Graphics.frame_rate if dt.nil?
      @timer -= dt.to_f * Graphics.frame_rate
      if @timer <= 0
        @timer = 0
        @timer_working = false
      end
    end

    def timer_start(seconds)
      @timer = seconds.to_f * Graphics.frame_rate
      @timer_working = true
    end

    def timer_seconds
      @timer / Graphics.frame_rate.to_f
    end

    # Audio-Delegation: Argument ist XP-gewohnt Hash/RPG::AudioFile-ähnlich
    # oder ein nackter Name. Seit Etappe 22 (T2) wie im XP-Defaultscript:
    #   - nil bzw. leerer Name stoppt (bgm_play(nil) = bgm_stop),
    #   - bgm_fade/bgs_fade erwarten SEKUNDEN (XP: time * 1000 an RGSS),
    #   - bgm_memorize/bgm_restore (XP 247/248) merken und spielen wieder,
    #   - playing_bgm/playing_bgs liefern den zuletzt gesetzten Eintrag.
    def bgm_play(audio)
      if leer?(audio)
        @playing_bgm = nil
        return Audio.bgm_stop
      end
      @playing_bgm = audio
      Audio.bgm_play(*audio_args(audio))
    end

    def bgm_stop = Audio.bgm_stop

    def bgm_fade(time)
      @playing_bgm = nil
      Audio.bgm_fade(time.to_f * 1000.0)
    end

    def bgm_memorize = (@memorized_bgm = @playing_bgm)
    def bgm_restore  = bgm_play(@memorized_bgm)
    def playing_bgm  = @playing_bgm

    def bgs_play(audio)
      if leer?(audio)
        @playing_bgs = nil
        return Audio.bgs_stop
      end
      @playing_bgs = audio
      Audio.bgs_play(*audio_args(audio))
    end

    def bgs_stop = Audio.bgs_stop

    def bgs_fade(time)
      @playing_bgs = nil
      Audio.bgs_fade(time.to_f * 1000.0)
    end

    def bgs_memorize = (@memorized_bgs = @playing_bgs)
    def bgs_restore  = bgs_play(@memorized_bgs)
    def playing_bgs  = @playing_bgs

    def me_play(audio)
      if leer?(audio)
        return Audio.me_stop
      end
      Audio.me_play(*audio_args(audio))
    end

    def se_play(audio)  = Audio.se_play(*audio_args(audio))
    def se_stop         = Audio.se_stop
    def me_stop         = Audio.me_stop

    def rgss_version = VERSION

    private

    # XP: kein AudioFile oder ein leerer Name bedeutet "stoppen".
    def leer?(audio)
      return true if audio.nil?
      # A8/B-3: RPG::AudioFile aus der XP-Datenbank (name-Accessor).
      return audio.name.to_s.strip.empty? if audio.respond_to?(:name) && !audio.is_a?(Hash)

      h = audio.respond_to?(:to_h) ? audio.to_h : audio
      return audio.to_s.strip.empty? if h.is_a?(String) || h.is_a?(Symbol)
      return true unless h.respond_to?(:[])

      name = h[:name] || h['name']
      name.to_s.strip.empty?
    end

    def audio_args(audio)
      return [audio] if audio.is_a?(String) || audio.is_a?(Symbol)
      # A8/B-3: RPG::AudioFile (XP-Datenbank) hat name/volume/pitch-Accessor.
      if audio.respond_to?(:name) && audio.respond_to?(:volume) && !audio.is_a?(Hash)
        return [audio.name.to_s, audio.volume || 100, audio.pitch || 100]
      end
      h = audio.respond_to?(:to_h) ? audio.to_h : audio
      h = h.transform_keys(&:to_s) if h.is_a?(Hash)
      [h['name'].to_s, h['volume'] || 100, h['pitch'] || 100]
    end
  end

  # ------------------------------------------------------------ $game_temp

  # Flüchtige Systemwerte (Etappe 19h) - in XP pro Szene neu, hier pro
  # RGSS.reset! (Kartenwechsel/F5). message_text/message_proc sind Ablage
  # für eigene Dialog-Scripts; player_passable? steuert, ob passable?
  # überhaupt prüft (XP: im Debug-Modus false).
  # Feldliste 1:1 aus XP-Defaultscript/000 - Game_Temp.rb (Defaultwerte
  # inklusive). Rune3D-Erweiterung: passable (XP hat das nicht - dort ist
  # Passierbarkeit reine Kartensache; hier schaltet es die Geländeprüfung
  # von $game_player.passable? ab, Default true).
  class GameTemp
    attr_accessor :map_bgm, :message_proc
    attr_accessor :choice_start, :choice_max, :choice_cancel_type, :choice_proc
    attr_accessor :num_input_start, :num_input_variable_id, :num_input_digits_max
    attr_accessor :message_window_showing, :common_event_id
    attr_accessor :in_battle, :battle_calling, :battle_troop_id
    attr_accessor :battle_can_escape, :battle_can_lose, :battle_proc
    attr_accessor :battle_turn, :battle_event_flags, :battle_abort
    attr_accessor :battle_main_phase, :battleback_name, :forcing_battler
    attr_accessor :shop_calling, :shop_id
    # XP 302: die Warenliste des Befehls. XP::Scene_Shop liest sie für
    # Window_ShopBuy - ohne dieses Feld wäre der XP-Laden leer.
    attr_accessor :shop_goods
    attr_accessor :name_calling, :name_actor_id, :name_max_char
    attr_accessor :menu_calling, :menu_beep, :save_calling, :debug_calling
    attr_accessor :player_transferring, :player_new_map_id
    attr_accessor :player_new_x, :player_new_y, :player_new_direction
    attr_accessor :transition_processing, :transition_name
    attr_accessor :gameover, :to_title, :last_file_index
    attr_accessor :debug_top_row, :debug_index
    attr_accessor :passable   # Rune3D-Erweiterung (siehe oben)

    def initialize
      @map_bgm = nil
      @message_queue = []      # A2: wartende Texte (XP kennt nur einen)
      @message_proc = nil
      @choice_start = 99
      @choice_max = 0
      @choice_cancel_type = 0
      @choice_proc = nil
      @num_input_start = 99
      @num_input_variable_id = 0
      @num_input_digits_max = 0
      @message_window_showing = false
      @common_event_id = 0
      @in_battle = false
      @battle_calling = false
      @battle_troop_id = 0
      @battle_can_escape = false
      @battle_can_lose = false
      @battle_proc = nil
      @battle_turn = 0
      @battle_event_flags = {}
      @battle_abort = false
      @battle_main_phase = false
      @battleback_name = ''
      @forcing_battler = nil
      @shop_calling = false
      @shop_id = 0
      @shop_goods = []
      @name_calling = false
      @name_actor_id = 0
      @name_max_char = 0
      @menu_calling = false
      @menu_beep = false
      @save_calling = false
      @debug_calling = false
      @player_transferring = false
      @player_new_map_id = 0
      @player_new_x = 0
      @player_new_y = 0
      @player_new_direction = 0
      @transition_processing = false
      @transition_name = ''
      @gameover = false
      @to_title = false
      @last_file_index = 0
      @debug_top_row = 0
      @debug_index = 0
      @passable = true
    end

    def player_passable? = @passable

    # A2: XP-Scripts setzen $game_temp.message_text = "..." und Scene_Map
    # öffnet daraus das Nachrichtenfenster. Rune3D nimmt den Text in eine
    # Warteschlange: mehrere Zuweisungen hintereinander gehen nicht verloren
    # (XP überschreibt sie), TempActions.tick spielt sie der Reihe nach ab.
    # nil/leer löscht die Warteschlange - wie XP das Fenster abbricht.
    def message_text
      @message_queue.first
    end

    def message_text=(text)
      if text.nil? || text.to_s.empty?
        @message_queue.clear
      else
        @message_queue << text.to_s
      end
    end

    # Alle wartenden Texte (Kopie) - für Tests und Debug-Szenen.
    def message_queue = @message_queue.dup

    # Nächsten Text entnehmen (nil = keiner wartet).
    def message_shift = @message_queue.shift
  end

  # ---------------------------------------------------------- $game_switches

  # Globale Schalter. RGSS nutzt Integer-IDs, Rune3D Namen - beides geht
  # (Integer werden zu "5", Namen bleiben "auftrag").
  class GameSwitches
    def [](name) = GameState.switch(schluessel(name))
    def []=(name, value)
      GameState.set_switch(schluessel(name), value)
      value
    end

    private

    # A8/B-2: registrierte XP-Integer-ID -> Rune3D-Name (XPCommandBridge);
    # sonst wie bisher name.to_s (Integer 7 -> "7", Namen bleiben).
    def schluessel(name)
      if name.is_a?(Integer) && defined?(XPCommandBridge) && XPCommandBridge.switch_name(name)
        XPCommandBridge.switch_name(name)
      else
        name.to_s
      end
    end
  end

  # --------------------------------------------------------- $game_variables

  class GameVariables
    def [](name) = GameState.variable(schluessel(name))
    def []=(name, value)
      GameState.set_variable(schluessel(name), value.to_f)
      value
    end

    private

    # A8/B-2: registrierte XP-Integer-ID -> Rune3D-Name (XPCommandBridge).
    def schluessel(name)
      if name.is_a?(Integer) && defined?(XPCommandBridge) && XPCommandBridge.variable_name(name)
        XPCommandBridge.variable_name(name)
      else
        name.to_s
      end
    end
  end

  # ---------------------------------------------------- $game_self_switches

  # Self-Switches (19d). Schlüssel wie XP: [karte, event, buchstabe] - das
  # Event darf die ID (Integer, wird über Game.events aufgelöst) oder der
  # Name sein. Alternativ der interne String-Schlüssel "karte|event|buchstabe".
  class GameSelfSwitches
    def [](key)
      k, letter = resolve(key)
      return false if k.nil?
      GameState.self_switch(k, letter)
    end

    def []=(key, value)
      k, letter = resolve(key)
      if k.nil?
        Rune::Log.warn("RGSS: Self-Switch-Schlüssel #{key.inspect} nicht aufgelöst")
        return value
      end
      GameState.set_self_switch(k, letter, value)
      value
    end

    private

    # Hinweis: Der Karten-Eintrag des XP-Schlüssels wird ignoriert -
    # Self-Switches lassen sich nur für die AKTUELLE Karte setzen (Game.map_id).
    def resolve(key)
      case key
      when Array
        return nil unless key.size == 3
        _karte, event, letter = key
        name = event.is_a?(String) ? event : name_fuer_id(event)
        return nil if name.nil? || name.to_s.empty?
        ["#{Game.map_id}|#{name}", letter.to_s]
      when String
        teile = key.split('|')
        teile.size == 3 ? ["#{teile[0]}|#{teile[1]}", teile[2]] : nil
      end
    end

    def name_fuer_id(id)
      liste = Game.respond_to?(:events) ? Game.events : []
      ev = liste.find { |e| e.respond_to?(:id) && e.id.to_i == id.to_i }
      ev&.name
    end
  end

  # ----------------------------------------------------------- $game_party
  # A8/B-5: BOOT-FALLBACK (Backend). GameParty/GamePlayer/GameMap/GameScreen
  # greifen nur, wenn XPBoot.load! keine XP-Game_*-Quelle findet (nacktes game/
  # ohne scripts.json/XP-Defaultscript/, z. B. runtime_boot_test). Im gepackten
  # Spiel tragen die XP-Defaultscripts 005-022 (B-1); dann sind diese Wrapper
  # ungenutzt. Sie delegieren live an Party/Game/Rune::Player/Weather.

  class GameParty
    def gold = Party.gold
    def gain_gold(amount) = Party.add_gold(amount.to_i)
    def lose_gold(amount) = Party.add_gold(-amount.to_i)

    # F3 (XP Game_Party): actors = Heldenliste, steps = Schrittzähler,
    # item_number = XP-Name für item_count.
    def actors = Party.actors
    def steps = Party.steps
    # XP nennt Daten beim Integer-Index ($game_party.item_number(1)), Rune3D
    # bei der String-ID. Diese Grenze wird HIER übersetzt - sonst zählte ein
    # XP-Fenster (Window_ShopSell/ShopStatus/EquipItem) immer 0, weil der Bestand
    # unter 'heiltrank' liegt und nicht unter '1'. String-IDs (Engine-eigener
    # Code, Projekt-Skripte) gehen unverändert durch.
    def item_number(name) = Party.item_count(RGSS.data_key(:items, name).to_s)

    # A2 (XP Game_Party): weapon_number/armor_number zählen den Bestand
    # (optional samt angelegter Stücke) - Bedingung 111 fragt sie ab.
    def weapon_number(id, include_equipment: false)
      schluessel = RGSS.data_key(:weapons, id) || id
      Party.equipment_count('weapons', schluessel, include_equipment: include_equipment)
    end

    def armor_number(id, include_equipment: false)
      schluessel = RGSS.data_key(:armors, id) || id
      Party.equipment_count('armors', schluessel, include_equipment: include_equipment)
    end

    # A2: XP liest $game_party.weapons/armors als Hash {id => Anzahl} und
    # verändert ihn über gain_weapon/lose_weapon (111/126/127/128).
    def weapons = Party.equipment_stock('weapons')
    def armors = Party.equipment_stock('armors')

    def gain_weapon(id, count = 1)
      Party.change_equipment_stock('weapons', RGSS.data_key(:weapons, id) || id, count.to_i)
    end

    def lose_weapon(id, count = 1)
      Party.change_equipment_stock('weapons', RGSS.data_key(:weapons, id) || id,
                                   count.to_i, operation: 'subtract')
    end

    def gain_armor(id, count = 1)
      Party.change_equipment_stock('armors', RGSS.data_key(:armors, id) || id, count.to_i)
    end

    def lose_armor(id, count = 1)
      Party.change_equipment_stock('armors', RGSS.data_key(:armors, id) || id,
                                   count.to_i, operation: 'subtract')
    end

    # Fertigkeiten (20a): XP kennt actor.skills / actor.learn_skill.
    def skills(actor) = Party.skills(actor)
    def learn_skill(actor, skill_id) = Party.learn_skill(actor, skill_id.to_s)
    def forget_skill(actor, skill_id) = Party.forget_skill(actor, skill_id.to_s)

    def items = Party.items
    def item_count(name) = item_number(name)
    def gain_item(name, count = 1) = Party.add_item(RGSS.data_key(:items, name).to_s, count.to_i)
    def lose_item(name, count = 1) = Party.take_item(RGSS.data_key(:items, name).to_s, count.to_i)
    def use_item(name, target_id = nil, target: target_id)
      Party.use_item(RGSS.data_key(:items, name).to_s, target: target)
    end

    # Rune3D-Zusatz (kein RGSS): ganze Party heilen, wie der heal-Befehl.
    def heal_all(amount = 0) = Party.heal_all(amount.to_i)
  end

  # ---------------------------------------------------------- $game_player

  # Der Spieler in 3D: Rune3D-x/z sind Weltkoordinaten. ACHTUNG (F6): die
  # XP-Leser y/z sind die KARTENEBENE (x/z-Kachel), nicht die Welthöhe -
  # $game_player.y == $game_player.z == Welt-z, die Höhe steckt nur in
  # position[1]. moveto setzt ihn auf den Boden (Game.gy) wie der
  # teleport-Befehl.
  class GamePlayer
    def position = Rune::Player.position
    def x = Rune::Player.position[0]
    # F6: XP-y ist die Kartenebene (= Welt-z), NICHT die Welthöhe!
    def y = Rune::Player.position[2]
    def z = Rune::Player.position[2]

    def moveto(x, z, yaw: Math::PI)
      Rune::Player.teleport(x.to_f, Game.gy(x.to_f, z.to_f) + 0.2, z.to_f)
      Game.reset_step_tracking if Game.respond_to?(:reset_step_tracking)
      Rune::Camera.yaw = yaw.to_f
    end

    # XP Game_Character: Blickrichtung 2/4/6/8, Schrittzähler und
    # Encounter-Zähler (022 - Game_Player.rb). increase_steps wird von der
    # Schritt-Sound-Logik in Game.update gerufen.
    def steps
      @steps ||= 0
    end

    def encounter_count
      @encounter_count ||= 0
    end

    def direction
      @direction ||= 2
    end

    def direction=(value)
      @direction = [2, 4, 6, 8].include?(value.to_i) ? value.to_i : 2
    end

    def increase_steps
      @steps = (@steps || 0) + 1
      # F3 (XP): der Parteizähler zählt mit - so fragt $game_party.steps ab.
      Party.increase_steps if defined?(Party) && !move_route_forcing
    end

    # --- F6: fehlende XP-Methoden (No-Ops, damit XP-Skripte nicht crashen) ---

    # Blickrichtung "gerade ausrichten" (XP: Sprite-Offset zurücksetzen).
    def straighten; end

    def turn_down
      self.direction = 2
    end

    def turn_left
      self.direction = 4
    end

    def turn_right
      self.direction = 6
    end

    def turn_up
      self.direction = 8
    end

    # Transparenz/Through als reine Zustands-Flags (Rune3D zeichnet den
    # Spieler unverändert; der Zustand existiert für XP-Skripte).
    def transparent
      @transparent ||= false
    end

    def transparent=(value)
      @transparent = !!value
    end

    def through
      @through ||= false
    end

    def through=(value)
      @through = !!value
    end

    # Eine erzwungene Spieler-Route läuft über Mover (nicht über die
    # Editor-Route des Spielers). Immer ein echtes true/false (XP erwartet
    # einen Booleschen Wert, auch ohne geladenes Mover).
    def move_route_forcing
      return false unless defined?(Mover) && Mover.respond_to?(:routes)

      Mover.routes.any?(&:spieler)
    end

    # A2: Bewegungsstatus echt. Eine laufende Bewegungsroute zählt immer;
    # sonst entscheidet die zurückgelegte Strecke zwischen zwei update-
    # Aufrufen (die Engine treibt die Physik, nicht dieses Objekt).
    BEWEGUNG_MIN = 0.0001   # Meter: kleiner als ein Millimeter = Stand

    def moving?
      return true if move_route_forcing

      @moving == true
    end

    # A2: Bildschirmkoordinaten wie XP (screen_x/screen_y). Die Kamera folgt
    # dem Spieler, er steht darum in der Bildmitte - Characters rechnet das
    # für alle Figuren gleich (32 px je Meter).
    def screen_x
      defined?(Characters) ? Characters.wert(:spieler, 'screen_x').to_i : Graphics.width / 2
    end

    def screen_y
      defined?(Characters) ? Characters.wert(:spieler, 'screen_y').to_i : Graphics.height / 2
    end

    # A2: XP terrain_tag gibt es als Kachelnummer nicht; Rune3D meldet die
    # Bodenhöhe als Geländewert (dokumentierte 3D-Abweichung, A10).
    def terrain_tag
      defined?(Characters) ? Characters.wert(:spieler, 'terrain_id').to_i : 0
    end

    # Kamera-/Sprite-Zentrierung gibt es in 3D automatisch (Kamera folgt).
    def center(_x = nil, _y = nil); end

    # XP ruft Game_Player#update aus der Szenen-Schleife. Die Physik treibt
    # die Engine; hier wird nur der Bewegungsstatus nachgeführt (A2).
    def update
      pos = Rune::Player.position
      if @letzte_position
        dx = pos[0].to_f - @letzte_position[0]
        dz = pos[2].to_f - @letzte_position[2]
        @moving = Math.sqrt((dx * dx) + (dz * dz)) > BEWEGUNG_MIN
      end
      @letzte_position = [pos[0].to_f, pos[1].to_f, pos[2].to_f]
      nil
    end

    # XP Game_Player#make_encounter_count (022): rand(n) + rand(n) + 1 mit
    # n = encounter_step der Karte (Default 30) - im Mittel n Schritte bis
    # zum nächsten Zufallskampf. Wird beim Kartenbetreten und beim
    # Kampfstart neu gewürfelt (Game.enter_map / Game.update).
    def make_encounter_count
      n = ($game_map && $game_map.encounter_step) || 30
      n = 30 if n <= 0
      @encounter_count = rand(n) + rand(n) + 1
    end

    # XP: nur herunterzählen, nie unter 0 - das Neu-Würfeln übernimmt
    # make_encounter_count, wenn der Kampf wirklich startet (Game.update).
    def decrease_encounter_count
      return if @encounter_count.nil? || @encounter_count <= 0

      @encounter_count -= 1
    end

    # Passierbar (Etappe 19h, seit 19k.3 vollständig): innerhalb der Karten-
    # grenzen, keine zu hohe Geländestufe, keine Block-Zone und kein
    # Hindernis (Objekt-Kasten über der Steiggrenze). Richtungen wie XP:
    # 2=unten (+z), 4=links (-x), 6=rechts (+x), 8=oben (-z) - ohne
    # Richtung wird die Zielstelle selbst geprüft.
    MAX_STUFE = 1.2   # Meter Höhenunterschied, die ein Schritt überwindet

    def passable?(x, z, direction = nil)
      return true unless $game_temp && $game_temp.player_passable?

      dx, dz = case direction.to_i
               when 2 then [0.0, 1.0]
               when 4 then [-1.0, 0.0]
               when 6 then [1.0, 0.0]
               when 8 then [0.0, -1.0]
               else [0.0, 0.0]
               end
      tx = x.to_f + dx
      tz = z.to_f + dz

      # Ohne Karte (RGSS.setup lief noch nicht) entfällt die Grenzprüfung -
      # die Geländestufe wird trotzdem geprüft.
      if $game_map
        w = $game_map.width
        h = $game_map.height
        return false if (w > 0 && (tx < 0 || tx > w)) || (h > 0 && (tz < 0 || tz > h))
        # Etappe 19k.2/19k.3: Block-Zonen der Karte und Objekt-Hindernisse
        # (Passage ist dieselbe Quelle, die auch NPCs und Routen fragen).
        return false if Passage.blockiert?(tx, tz)
      end

      # Die Stufe misst am SPIELER: (x, z) ist der Ausgangspunkt des Schritts
      # (XP: x/y des Events), aber ob das Ziel erreichbar ist, entscheidet der
      # Höhenunterschied zur aktuellen Spielerposition - der übergebene Punkt
      # kann anywhere sein (Scripts prüfen oft voraus).
      px, _py, pz = Rune::Player.position
      (Game.gy(tx, tz) - Game.gy(px, pz)).abs <= MAX_STUFE
    end

    # A2: XP fragt Kachel-IDs ab. Rune3D malt Gelände statt Kacheln zu
    # setzen, darum gibt es keine Kachelnummer (0) - der Geländewert ist
    # die Bodenhöhe (wie Characters.terrain_id, dokumentiert in A10).
    def tile_id(_x, _z, _layer = 0) = 0

    def terrain_tag(x, z)
      defined?(Game) && Game.respond_to?(:gy) ? Game.gy(x.to_f, z.to_f).to_f.round : 0
    end

    def refresh; end
  end

  # ------------------------------------------------------------- $game_map

  class GameMap
    def map_id = Game.map_id
    def display_name = (Game.map || {})['name']

    # F3 (XP-Gleichheit): $game_map.events ist ein Hash {id => Event}.
    # Rune3D hält Events als Array in Game.events - hier als ID-Hash view.
    def events
      liste = Game.respond_to?(:events) ? Game.events : []
      liste.each_with_object({}) { |e, h| h[e.id] = e }
    end

    def npcs = Game.respond_to?(:npcs) ? Game.npcs : []

    # Event per ID oder Name (RGSS nutzt IDs; Rune3D erlaubt beides).
    # Achtung: Event-IDs sind optional (Default 0) - deshalb NICHT per
    # to_i über einen Strang vergleichen, sonst trifft die Namenssuche
    # ('Wache'.to_i == 0) jedes Event mit Default-ID.
    def event(id_or_name)
      werte = events.values
      if id_or_name.is_a?(Integer)
        werte.find { |e| e.id.to_i == id_or_name }
      else
        name = id_or_name.to_s
        werte.find { |e| e.name == name } ||
          werte.find { |e| e.id.to_i == name.to_i && !name.empty? }
      end
    end

    def width
      terrain = (Game.map || {})['terrain'] || {}
      (terrain['width'] || terrain['size'] || 0).to_f
    end

    def height
      terrain = (Game.map || {})['terrain'] || {}
      (terrain['height'] || terrain['size'] || 0).to_f
    end

    # XP Game_Map#valid?: liegt (x, z) innerhalb der Karte?
    def valid?(x, z)
      w = width
      h = height
      return false if (w > 0 && (x.to_f < 0 || x.to_f > w)) ||
                      (h > 0 && (z.to_f < 0 || z.to_f > h))

      true
    end

    # Etappe 19k.2: Block-Zonen der Karte ("blocked": [{x,z,w,h}] mit
    # x/z = Mitte in Weltmetern, w/h = Größe). Die Physik blockt sie über
    # alle Höhen (unsichtbare Wände, kein Überspringen); passable? und
    # eigene Scripts fragen blocked? ab. Seit 19k.3 liegt die Rechnung in
    # Passage (eine Quelle für Spieler, NPCs und Bewegungs-Routen).
    def blocked_zones = Passage.zonen

    def blocked?(x, z) = Passage.zone?(x, z)

    # Etappe 19k.3: zusätzlich die Objekt-Hindernisse (nur mit Engine).
    def hindernis?(x, z) = Passage.hindernis?(x, z)

    # Etappe 19l: Zufallskämpfe der Karte (XP Game_Map#encounter_list/
    # #encounter_step, 016). Karten-JSON:
    #   "encounters": { "troops": ["waldweg", "banditen"], "steps": 30 }
    # troops: nicht-leere Truppen-IDs aus database.json (Zufallswahl);
    # steps:  positive ganze mittlere Schrittzahl (XP-Default 30).
    # Ungültige IDs werden übersprungen; ungültige steps ergeben 30.
    def encounter_list
      enc = (Game.map || {})['encounters']
      return [] unless enc.is_a?(Hash)

      troops = enc['troops']
      return [] unless troops.is_a?(Array)

      troops.select { |t| t.is_a?(String) && !t.strip.empty? }
    end

    # A2: XP Game_Map#passable?(x, y, d) fragt die Kachel-Passage in eine
    # Richtung. Rune3D hat keine Kacheln, aber Blockzonen und Objekt-
    # hindernisse (Passage) - geprüft wird das Zielfeld einen Meter weiter.
    # d = 2/4/6/8 (unten/links/rechts/oben), 0 = nur das Feld selbst.
    RICHTUNG_SCHRITT = { 2 => [0, 1], 4 => [-1, 0], 6 => [1, 0], 8 => [0, -1] }.freeze

    def passable?(x, z, d = 0)
      dx, dz = RICHTUNG_SCHRITT[d.to_i] || [0, 0]
      nx = x.to_f + dx
      nz = z.to_f + dz
      return false unless valid?(nx, nz)
      return true unless defined?(Passage)

      !Passage.blockiert?(nx, nz)
    end

    # A2: XP Game_Map#setup(map_id) lädt eine Karte. Rune3D wechselt über
    # Game.enter_map (die Engine hält Terrain, Objekte und Musik zusammen).
    def setup(map_id)
      return false unless defined?(Game) && Game.respond_to?(:enter_map)

      Game.enter_map(map_id)
      true
    end

    def encounter_step
      enc = (Game.map || {})['encounters']
      return 30 unless enc.is_a?(Hash)

      n = enc['steps']
      return n if n.is_a?(Integer) && n.positive?
      return n.to_i if n.is_a?(Float) && n.finite? && n >= 1 && n == n.floor

      30
    end
  end

  # ---------------------------------------------------------- $game_screen

  # Wetter wie bei XP über $game_screen. RGSS-Zahlen (0=kein, 1=Regen,
  # 2=Schnee, 3=Sturm) und Rune3D-Namen (kein/regen/schnee, auch englisch)
  # werden beide verstanden; Sturm gibt es noch nicht -> dichter Schnee.
  class GameScreen
    # XP-Zustände (005 - Game_Screen.rb). A2: tone wirkt über den Himmel,
    # flash/shake über ScreenFx, pictures über das Bild-Backend (Pictures).
    attr_reader :tone, :flash_color, :weather_max

    def initialize
      @tone = [0.0, 0.0, 0.0, 0.0]
      @flash_color = [0.0, 0.0, 0.0, 0.0]
      @shake_power = 0
      @shake_speed = 0
      @shake_duration = 0
      @shake = 0
      @weather_type = 0
      @weather_max = 0.0
    end

    def start_tone_change(tone, duration = 0)
      # XP-Tone-Objekte (red/green/blue/gray) ebenso wie [r, g, b, grau].
      tone = [tone.red, tone.green, tone.blue, tone.gray] if tone.respond_to?(:red) && tone.respond_to?(:gray)
      @tone = Array(tone).map(&:to_f)
      @tone_duration = duration.to_i   # Verlauf: Backlog (Wert gilt sofort)
      # Etappe 35: jetzt wirklich sichtbar - Tönung über den Himmel-Renderer.
      if defined?(Game) && Game.respond_to?(:set_sky)
        Game.set_sky('tone' => (@tone + [0.0, 0.0, 0.0, 0.0]).first(4))
      end
    end

    # A2: Blitz und Wackeln wirken jetzt wirklich (ScreenFx ist dasselbe
    # Backend, das die Befehle flash/shake nutzen). XP zählt die Dauer in
    # Frames; die Farbe darf ein RPG::Color, [r,g,b] oder 0xRRGGBB sein.
    def start_flash(color, duration)
      werte = color.respond_to?(:red) ? [color.red, color.green, color.blue] : Array(color)
      @flash_color = werte.map(&:to_f)
      @flash_duration = duration.to_i
      staerke = color.respond_to?(:alpha) ? color.alpha.to_i : ScreenFx::MAX_STAERKE
      ScreenFx.flash(werte, strength: staerke, frames: @flash_duration) if defined?(ScreenFx)
    end

    def start_shake(power, speed, duration)
      @shake_power = power.to_i
      @shake_speed = speed.to_i
      @shake_duration = duration.to_i
      return unless defined?(ScreenFx)

      ScreenFx.shake(power: @shake_power, speed: @shake_speed, frames: @shake_duration)
    end

    # A2: laufender Wackel-Versatz (XP liest $game_screen.shake pro Frame).
    def shake
      return @shake unless defined?(ScreenFx) && ScreenFx.respond_to?(:shake_aktuell)

      zustand = ScreenFx.shake_aktuell
      zustand ? zustand[:x].to_f : @shake
    end

    # A2: Bilder leben im Backend (Pictures). XP greift über
    # $game_screen.pictures[n] auf Game_Picture-Objekte zu - diese Ansicht
    # liefert dieselben Nummern als RGSS::GamePicture (show/move/rotate/
    # start_tone_change/erase wirken sofort auf dem echten Bild).
    def pictures
      @picture_view ||= PictureView.new
    end

    # XP Game_Screen#update: Bilder und Effekte ticken in der Engine
    # (Game.update); der Haken bleibt für Scripts erhalten.
    def update; end

    # A2: Ansicht der Bildnummern. `[]` liefert immer ein Objekt (auch für
    # leere Nummern, wie XP), `each`/`size` nur die gezeigten Bilder.
    class PictureView
      include Enumerable

      def [](nummer)
        GamePicture.new(nummer.to_i)
      end

      def each(&block)
        return enum_for(:each) unless block

        nummern.each { |n| block.call(GamePicture.new(n)) }
        self
      end

      def size = nummern.size
      alias length size

      def empty? = nummern.empty?

      def to_a = nummern.map { |n| GamePicture.new(n) }

      private

      def nummern
        return [] unless defined?(Pictures) && Pictures.respond_to?(:alle)

        Pictures.alle.keys.sort
      end
    end

    def weather(type = 'kein', power = 1.0)
      name = case type
             when 0, nil, 'kein', 'none'    then 'kein'
             when 1, 'regen', 'rain'        then 'regen'
             when 2, 'schnee', 'snow'       then 'schnee'
             when 3, 'sturm', 'storm'       then 'schnee'
             else type.to_s
             end
      Weather.set(name, power.to_f)
      @weather_type = type.is_a?(Integer) ? type : 0
      @weather_max = power.to_f
    end

    # XP liefert die RGSS-Zahl (0/1/2/3) - Rune3D-Namen werden zurückgemappt.
    def weather_type
      case Weather.type
      when 'regen'  then 1
      when 'schnee' then 2
      else 0
      end
    end

    def weather_intensity = Weather.intensity
  end

  # ------------------------------------------------------------- $data_*

  # Datenbank als RGSS-Globale (ROADMAP A1 / Stufe S3). XP nutzt Integer-
  # Indizes in Arrays ($data_actors[1]) und Objekte mit Methoden (actor.name).
  # Der Adapter RPG.from_database übersetzt die Rune3D-Datenbank (JSON,
  # String-IDs) verlustfrei in dieses Modell; Index 0 bleibt wie in XP nil.
  # Die Quelldaten (Database.database/system) bleiben dabei unangetastet.
  def self.load_data_globals
    # ::Database - sonst sucht Ruby die Konstante im RGSS-Modul (NameError).
    ergebnis = ::RPG.from_database(::Database.database, ::Database.system)
    daten = ergebnis[:data]
    @data_index = ergebnis[:index]
    @daten = daten # A8/B-3: Cache für load_data("Data/Actors.rxdata") etc.
    $data_actors        = daten[:actors]
    $data_classes       = daten[:classes]
    $data_items         = daten[:items]
    $data_skills        = daten[:skills]
    $data_states        = daten[:states]
    $data_weapons       = daten[:weapons]
    $data_armors        = daten[:armors]
    $data_enemies       = daten[:enemies]
    $data_troops        = daten[:troops]
    $data_animations    = daten[:animations]
    $data_tilesets      = daten[:tilesets]
    $data_common_events = daten[:common_events]
    $data_system        = daten[:system]
  end

  # A8/B-3: XP-Datenbankdateien (Data/Actors.rxdata ...) auf die Schlüssel
  # der RPG.from_database-Daten abbilden. Die XP-Szenen (Scene_Title & Co.)
  # laden sie wie in XP über load_data; Rune3D liefert sie aus der JSON-DB.
  DATEN_DATEIEN = {
    'Actors' => :actors, 'Classes' => :classes, 'Skills' => :skills,
    'Items' => :items, 'Weapons' => :weapons, 'Armors' => :armors,
    'Enemies' => :enemies, 'Troops' => :troops, 'States' => :states,
    'Animations' => :animations, 'Tilesets' => :tilesets,
    'CommonEvents' => :common_events, 'System' => :system
  }.freeze

  # Liefert die RPG::*-Daten zu einer XP-Datenbankdatei (oder nil). Nutzt den
  # Cache aus load_data_globals; fehlt er, wird frisch aus der Datenbank gebaut.
  def self.daten_aus_datei(name)
    schluessel = DATEN_DATEIEN[name.to_s]
    return nil unless schluessel

    @daten ||= ::RPG.from_database(::Database.database, ::Database.system)[:data]
    @daten[schluessel]
  end

  # ID<->Index-Brücke: Rune3D nennt Daten beim Namen/bei der String-ID, XP
  # beim Integer-Index. data_id(:skills, 'kraftschlag') #=> 1. nil, wenn es
  # den Eintrag nicht gibt. Die Tabelle wird bei load_data_globals gebaut.
  def self.data_index
    @data_index ||= {}
  end

  def self.data_id(sammlung, schluessel)
    return schluessel if schluessel.is_a?(Integer)

    data_index[sammlung.to_sym]&.[](schluessel.to_s)
  end

  # ------------------------------------------------------- Game_Picture (A2)
  # XP Game_Picture (006) als dünne Hülle über dem Bild-Backend. Alle Leser
  # fragen den echten Stand, alle Schreiber wirken sofort - ein Script, das
  # $game_screen.pictures[1].move(...) aufruft, bewegt damit das Bild.
  class GamePicture
    attr_reader :number

    def initialize(number)
      @number = number.to_i
    end

    def stand
      defined?(Pictures) && Pictures.respond_to?(:get) ? Pictures.get(@number) : nil
    end
    private :stand

    def name
      s = stand
      s ? File.basename(s[:datei].to_s, '.*') : ''
    end

    def origin = stand ? stand[:origin] : 0
    def x = stand ? stand[:x].to_f : 0.0
    def y = stand ? stand[:y].to_f : 0.0
    def zoom_x = stand ? stand[:zoom_x].to_f : 100.0
    def zoom_y = stand ? stand[:zoom_y].to_f : 100.0
    def opacity = stand ? stand[:opacity].to_i : 255
    def blend_type = stand ? stand[:blend].to_i : 0
    def angle = stand ? stand[:angle].to_f : 0.0

    # XP liefert ein Tone-Objekt (red/green/blue/gray), das Backend einen
    # Hash - hier wird der Hash in ein Tone gekleidet, wenn es die Klasse gibt.
    def tone
      werte = stand ? stand[:tone] : { r: 0, g: 0, b: 0, gray: 0 }
      return werte unless defined?(Tone)

      Tone.new(werte[:r], werte[:g], werte[:b], werte[:gray])
    end

    # XP show(number ist schon gesetzt, name, origin, x, y, zoom_x, zoom_y,
    #          opacity, blend_type)
    def show(name, origin = 0, x = 0, y = 0, zoom_x = 100, zoom_y = 100,
             opacity = 255, blend_type = 0)
      return false unless defined?(Pictures)

      Pictures.show(@number, name.to_s, x: x, y: y, zoom_x: zoom_x, zoom_y: zoom_y,
                    opacity: opacity, blend: blend_type, origin: origin)
    end

    # XP move(duration, origin, x, y, zoom_x, zoom_y, opacity, blend_type) -
    # duration in FRAMES (das Backend rechnet selbst in Sekunden um).
    def move(duration = 0, origin = 0, x = 0, y = 0, zoom_x = 100, zoom_y = 100,
             opacity = 255, blend_type = 0)
      return false unless defined?(Pictures)

      Pictures.move(@number, x: x, y: y, zoom_x: zoom_x, zoom_y: zoom_y,
                    opacity: opacity, blend: blend_type, origin: origin,
                    frames: duration.to_i)
    end

    # XP rotate(speed): Grad pro Frame.
    def rotate(speed)
      return false unless defined?(Pictures)

      Pictures.rotate(@number, speed: speed)
    end

    # XP start_tone_change(tone, duration) - Tone-Objekt oder Hash.
    def start_tone_change(tone, duration = 0)
      return false unless defined?(Pictures)

      werte = if tone.respond_to?(:red)
                { r: tone.red, g: tone.green, b: tone.blue, gray: tone.gray }
              elsif tone.is_a?(Hash)
                { r: tone[:r] || tone['r'], g: tone[:g] || tone['g'],
                  b: tone[:b] || tone['b'], gray: tone[:gray] || tone['gray'] }
              else
                r, g, b, gray = Array(tone)
                { r: r, g: g, b: b, gray: gray }
              end
      Pictures.tint(@number, tone: werte.transform_values { |v| v.to_i },
                    frames: duration.to_i)
    end

    def erase
      return false unless defined?(Pictures)

      Pictures.erase(@number)
    end

    # XP Game_Picture#update treibt Drehung/Übergang; das macht Pictures.update.
    def update; end
  end

  # ------------------------------------------------ $game_troop / $game_battle
  # A2: Kampf-Skripte erwarten diese Globalen. Rune3D führt den Kampf in
  # Battle (eine Quelle für Zustände, Runden und Ergebnis) - die Wrapper
  # lesen live daraus, statt einen zweiten Zustand zu halten.
  class GameTroop
    def enemies = kampf? ? Battle.enemies : []
    def members = enemies
    def size = enemies.size
    def empty? = enemies.empty?
    def exist? = enemies.any? { |e| !e.dead? }
    def dead? = enemies.all?(&:dead?)

    def [](index) = enemies[index.to_i]

    def each(&block) = enemies.each(&block)

    # XP: Truppen-ID der laufenden Begegnung (1-basiert in XP, hier die
    # Rune3D-ID aus database.json).
    def troop_id
      defined?($game_temp) && $game_temp ? $game_temp.battle_troop_id : 0
    end

    def turn_count = kampf? ? Battle.turn.to_i : 0

    private

    def kampf?
      defined?(Battle) && Battle.respond_to?(:active?) && Battle.active?
    end
  end

  class GameBattle
    def in_battle? = kampf?
    alias in_battle in_battle?

    def turn_count = kampf? ? Battle.turn.to_i : 0
    def actors = kampf? ? Battle.actors : []
    def enemies = kampf? ? Battle.enemies : []
    def phase = kampf? ? Battle.phase : nil
    def result = kampf? ? Battle.result : nil
    def can_escape? = !kampf? || Battle.can_escape
    def can_lose? = kampf? && Battle.can_lose
    def log = kampf? ? Battle.log : []

    # XP $game_battle.forcing_battler / abort: die Flags liegen in $game_temp.
    def forcing_battler
      defined?($game_temp) && $game_temp ? $game_temp.forcing_battler : nil
    end

    def abort!
      Battle.abort! if kampf?
    end

    private

    def kampf?
      defined?(Battle) && Battle.respond_to?(:active?) && Battle.active?
    end
  end

  # A8/B-1: Umkehrung von data_id - der Rune3D-String-ID eines 1-basierten
  # XP-Index. Die XP-Defaultscripts rufen gain_item(1, 3) mit Integer-Index;
  # das Backend (Party) kennt String-IDs ('heiltrank'). Diese Brücke übersetzt.
  # nil, wenn der Index außerhalb der Sammlung liegt.
  def self.data_key(sammlung, index)
    return index unless index.is_a?(Integer)

    liste = ::Database.database[sammlung.to_s]
    return nil unless liste.is_a?(Array)

    eintrag = liste[index - 1]
    eintrag.is_a?(Hash) ? eintrag['id'].to_s : nil
  end

  # Alle $game_*-Globalen bei Game.setup (Start/F5) neu besetzen. Die
  # Wrapper delegieren live; enter_map braucht kein erneutes setup.
  def self.setup
    # A8/3.9: Ruby-1.8-Idiome und print/p als Meldungsfenster bereitstellen,
    # BEVOR die XP-Defaultscripts und Projekt-Scripts laufen (Fremdscripts).
    RGSSCompat.install!
    $game_temp          = GameTemp.new
    $game_system        = GameSystem.new
    $game_switches      = GameSwitches.new
    $game_variables     = GameVariables.new
    $game_self_switches = GameSelfSwitches.new
    $scene              = nil   # eigene Szenen setzen Scripts selbst
    load_data_globals
    # A8/B-1: die echten XP-Game_*-Defaultscripts (005-022) tragen die
    # Spielobjekte, an das 3D-/GameState-Backend gekoppelt (xp_boot.rb).
    # Sind sie nicht verfügbar (weder scripts.json noch XP-Defaultscript/),
    # bleiben die RGSS::Game*-Wrapper oben aktiv, damit das Spiel bootet.
    if XPBoot.load!
      XPBoot.setup!
    else
      $game_party  = GameParty.new
      $game_player = GamePlayer.new
      $game_map    = GameMap.new
      $game_screen = GameScreen.new
    end
    # A2: Kampf-Globalen gibt es in beiden Fällen - sie lesen live aus Battle
    # und überschreiben nichts, was die XP-Scripts selbst tragen würden.
    $game_troop  = GameTroop.new unless defined?($game_troop) && $game_troop
    $game_battle = GameBattle.new unless defined?($game_battle) && $game_battle
    Rune::Log.info("RGSS-Schicht bereit (#{VERSION})")
  end

  # Flüchtige RGSS-Dinge verwerfen (Kartenwechsel, F5):
  # Sprites/Fenster/$scene und $game_temp sind nicht speicherbar.
  def self.reset!
    Graphics.scene_reset! if defined?(Graphics) && Graphics.respond_to?(:scene_reset!)
    $game_temp = GameTemp.new
  end
end

# ============================================================================
#  Graphics (RGSS1): Fade-Kommandos auf der Rune3D-Bildschirmblende (19d).
#  Frame-Zeiten rechnet die Schicht mit Graphics.frame_rate in Sekunden um.
# ============================================================================
module Graphics
  @frame_rate  = 40   # RGSS1-Default
  @frame_count = 0
  @frozen      = false

  class << self
    attr_accessor :frame_rate
    attr_accessor :frame_count # A8/B-3: XP setzt frame_count=0 (Spielzeit-Reset)
  end

  # Frame-Takt: die Engine (Rune.tick) ruft update/draw selbst - wer den
  # RGSS-Zähler führen will (Scripts, die frame_count lesen), ruft das hier.
  def self.update
    @frame_count += 1
    # Etappe 39: XP-Szenen rufen Graphics.update in ihrer Schleife. Im
    # Main-Fiber ist das der Frame-Yield; im Root-Fiber passiert nichts.
    Scripts.yield_frame if defined?(Scripts) && Scripts.respond_to?(:yield_frame)
  end

  # A4: Auflösung der Zeichenfläche. XP hat feste 640x480; Rune3D zeichnet
  # RGSS-Grafik in echte Fensterpixel (siehe graphics.rb/Plane), darum ist
  # das Fenster die Wahrheit - ohne Fenster (kopflose Tests) gilt der
  # XP-Vertrag 640x480. Skripte, die Fenster zentrieren, treffen damit beide
  # Fälle (bewusste Abweichung, A10).
  RGSS_BREITE = 640
  RGSS_HOEHE  = 480

  def self.width
    defined?(Rune::Window) && Rune::Window.respond_to?(:width) ? Rune::Window.width.to_i : RGSS_BREITE
  end

  def self.height
    defined?(Rune::Window) && Rune::Window.respond_to?(:height) ? Rune::Window.height.to_i : RGSS_HOEHE
  end

  # A4: Graphics.play_movie gibt es in Rune3D nicht - es gibt keinen
  # Video-Decoder im Backend. Statt eines stillen No-Ops wird der Aufruf
  # gemeldet (Log + Issue-Backlog, sichtbar in F10) und false zurückgegeben.
  def self.play_movie(filename)
    Rune::Log.warn("Graphics.play_movie('#{filename}'): kein Video-Backend (Rune3D)")
    if defined?(Issues) && Issues.respond_to?(:report)
      Issues.report('Graphics', "play_movie('#{filename}') ohne Video-Backend")
    end
    false
  end

  # Helligkeit 0..255 (RGSS). 255 = Bild sichtbar, 0 = schwarz.
  def self.brightness
    ((1.0 - Fade.alpha) * 255).round
  end

  def self.brightness=(value)
    v = value.to_f.clamp(0, 255)
    Fade.alpha = 1.0 - v / 255.0
  end

  def self.fadeout(frames)
    Fade.start('aus', frames.to_f / @frame_rate.to_f)
  end

  def self.fadein(frames)
    Fade.start('ein', frames.to_f / @frame_rate.to_f)
  end

  # A8/S5: freeze snapshottet das zuletzt gezeigte Bild (Rune::Gfx.freeze_frame,
  # C++-Frame-Snapshot); transition blendet es über `frames` Frames zum neuen
  # Bild aus. Kopflos (ohne Bindung) bleiben beide reine Zustandsmerker.
  # freeze_frame statt freeze: Object#freeze existiert immer, der respond_to?-
  # Guard muss die Bindung sicher erkennen können.
  # varchar/vague (RGSS-Übergangstextur) werden akzeptiert; die Engine blendet
  # linear — eine Muster-Textur ist nicht Teil des 640x480-Vertrags.
  def self.freeze
    @frozen = true
    if defined?(Rune::Gfx) && Rune::Gfx.respond_to?(:freeze_frame)
      Rune::Gfx.freeze_frame
    end
  end

  def self.frozen?
    @frozen
  end

  def self.transition(frames = 8, _varchar = '00', _vague = 20)
    @frozen = false
    n = frames.to_i
    n = 0 if n < 0
    if defined?(Rune::Gfx) && Rune::Gfx.respond_to?(:transition)
      Rune::Gfx.transition(n)
    else
      n
    end
  end

  # A8/B-3: XP ruft frame_reset nach langen Operationen (Kartenwechsel,
  # Textfenster) damit die Spielzeit nicht springt. Die Engine gibt den Takt
  # vor (Rune.tick) - hier ein No-Op, der den RGSS-Vertrag erfüllt.
  def self.frame_reset; end
end

# ============================================================================
#  Input (RGSS1): Konstanten und trigger?/press?/repeat?/dir4 auf Rune::Input.
#  Die Engine pollt die Tasten selbst - Input.update ist ein No-Op.
# ============================================================================
module Input
  DOWN  = 2
  LEFT  = 4
  RIGHT = 6
  UP    = 8
  A     = 11
  B     = 12
  C     = 13
  X     = 14
  Y     = 15
  Z     = 16
  L     = 17
  R     = 18
  SHIFT = 21
  CTRL  = 22
  ALT   = 23
  F5    = 25
  F6    = 26
  F7    = 27
  F8    = 28
  F9    = 29

  # RGSS-Konstante -> Rune3D-Tastensymbole. C (Bestätigen) liegt auf den
  # Tasten, die im Spiel ohnehin "benutzen/weiter" sind (E/Space/Enter),
  # B (Abbrechen) auf Esc wie im Menü.
  TASTEN = {
    DOWN => %i[down], LEFT => %i[left], RIGHT => %i[right], UP => %i[up],
    A => %i[shift], B => %i[escape], C => %i[space enter e],
    X => %i[x], Y => %i[y], Z => %i[z], L => %i[q], R => %i[r],
    SHIFT => %i[shift], CTRL => %i[ctrl], ALT => %i[alt],
    F5 => %i[f5], F6 => %i[f6], F7 => %i[f7], F8 => %i[f8], F9 => %i[f9],
  }.freeze

  # A4: RGSS-Tastenmodell. Die Engine pollt die Tasten selbst; `update`
  # hält zusätzlich fest, WIE LANGE eine Taste schon liegt - nur damit
  # repeat? wie in XP nach einer Pause im festen Takt weiterfeuert.
  # Ohne update-Aufruf bleibt repeat? == trigger? (alter Vertrag).
  REPEAT_START = 20      # Frames bis zum ersten Wiederholen (~0,5 s bei 40)
  REPEAT_TAKT  = 6       # Frames zwischen den Wiederholungen (~0,15 s)
  @gehalten = {}

  def self.update
    TASTEN.each_key do |button|
      if press?(button)
        @gehalten[button] = (@gehalten[button] || 0) + 1
      else
        @gehalten.delete(button)
      end
    end
    nil
  end

  # Nur für Tests/Neustart: den Wiederhol-Zähler leeren.
  def self.repeat_reset
    @gehalten = {}
  end

  # Ein Frame gedrückt? (Symbol-Argumente gehen direkt, z.B. :e)
  def self.trigger?(button)
    tasten(button).any? { |k| Rune::Input.pressed?(k) }
  end

  # Gehalten?
  def self.press?(button)
    tasten(button).any? { |k| Rune::Input.down?(k) }
  end

  # A4: Auto-Repeat wie XP - frisch gedrückt sofort, dann nach REPEAT_START
  # Frames im REPEAT_TAKT. Gezählt wird nur, wenn ein Script Input.update
  # ruft (die XP-Szenen tun das); ohne Zähler bleibt es bei trigger?.
  def self.repeat?(button)
    return true if trigger?(button)
    return false unless press?(button)

    seit = @gehalten[button]
    return false if seit.nil? || seit < REPEAT_START

    ((seit - REPEAT_START) % REPEAT_TAKT).zero?
  end

  # Richtung als RGSS-Zahl: 2=unten, 4=links, 6=rechts, 8=oben, 0=keine.
  def self.dir4
    return 2 if Rune::Input.down?(:down)
    return 4 if Rune::Input.down?(:left)
    return 6 if Rune::Input.down?(:right)
    return 8 if Rune::Input.down?(:up)

    0
  end

  # F3 (XP Input.dir8): Ziffernblock-Werte 1,2,3,4,6,7,8,9; 0 = keine.
  # Diagonalen entstehen aus zwei gedrückten Achsen (wie RGSS selbst:
  # 1=runter-links, 3=runter-rechts, 7=rauf-links, 9=rauf-rechts).
  def self.dir8
    runter = Rune::Input.down?(:down)
    rauf = Rune::Input.down?(:up)
    links = Rune::Input.down?(:left)
    rechts = Rune::Input.down?(:right)
    return 0 unless runter || rauf || links || rechts
    return 1 if runter && links
    return 3 if runter && rechts
    return 7 if rauf && links
    return 9 if rauf && rechts

    dir4
  end

  def self.tasten(button)
    return [button] if button.is_a?(Symbol)

    TASTEN[button] || []
  end
  private_class_method :tasten
end

# ============================================================================
#  Audio (RGSS1): bgm/bgs = Schleifen, se/me = Einmal-Sounds.
#  Lautstärke 0..100 wie RGSS. Seit Etappe 21 gilt:
#    1. Existiert eine WAV-Datei zum Namen (AudioFiles), wird sie gespielt -
#       mit Pitch (50..150 %) wie in XP.
#    2. Sonst fällt es auf den prozeduralen Klang zurück (Rune::Sound.loop/
#       play mit dem Basisnamen), damit alte Projekte weiterklingen.
#  bgm_fade/bgs_fade blenden über die angegebene Zeit aus - RGSS rechnet in
#  MILLISEKUNDEN (das XP-Defaultscript ruft time * 1000), wir intern in
#  Sekunden. Ohne Datei bleibt es beim sofortigen Stopp (prozedurale Loops
#  kennen keinen Fade).
#  Etappe 22 (T1): se_stop und me_stop stoppen wirklich; ein ME verstummt die
#  laufende Musik (XP: ME und BGM teilen den Kanal) und setzt sie NICHT
#  automatisch fort - das XP-Defaultscript spielt sie bei Bedarf neu.
# ============================================================================
module Audio
  @bgm = nil
  @bgm_datei = nil
  @bgs = nil
  @bgs_datei = nil
  # Etappe 22: zuletzt gestartete Einmal-Sounds (Namen, wie sie gespielt
  # wurden) - se_stop/me_stop brauchen sie, weil die Engine Stimmen nur über
  # den Namen stoppt. Begrenzt, damit lange Spielsitzungen nicht wachsen.
  MAX_EINMAL = 24
  @se = []
  @me = []

  # XP 241: eine neue Musik ersetzt die alte - die alte Datei wird gestoppt,
  # nicht nur "vergessen" (sonst liefen zwei Loops übereinander).
  def self.bgm_play(filename, volume = 100, pitch = 100)
    alt = @bgm_datei
    @bgm = basisname(filename)
    @bgm_datei = filename.to_s
    AudioFiles.stop(alt) if defined?(AudioFiles) && alt && alt != @bgm_datei
    if defined?(AudioFiles) && AudioFiles.loop(filename, volume: lautstaerke(volume), pitch: pitch)
      return
    end

    Rune::Sound.loop(@bgm, lautstaerke(volume))
  end

  def self.bgm_stop
    if defined?(AudioFiles)
      AudioFiles.stop(@bgm_datei) if @bgm_datei
      AudioFiles.stop(@bgm) if @bgm
      AudioFiles.stop("audio/bgm/#{@bgm}") if @bgm
    end
    Rune::Sound.stop(@bgm) if @bgm
    @bgm = nil
    @bgm_datei = nil
  end

  # Ausblenden über `time` MILLISEKUNDEN (RGSS-Vertrag, XP-Befehl 242 liefert
  # Sekunden und ruft bgm_fade(time * 1000)). Ohne Datei oder bei time <= 0
  # wird sofort gestoppt.
  def self.bgm_fade(time)
    ziel = @bgm_datei || @bgm
    if defined?(AudioFiles) && ziel && AudioFiles.fade_ms(ziel, time)
      return
    end

    bgm_stop
  end

  def self.bgs_play(filename, volume = 100, pitch = 100)
    alt = @bgs_datei
    @bgs = basisname(filename)
    @bgs_datei = filename.to_s
    AudioFiles.stop(alt) if defined?(AudioFiles) && alt && alt != @bgs_datei
    if defined?(AudioFiles) && AudioFiles.loop(filename, volume: lautstaerke(volume), pitch: pitch)
      return
    end

    Rune::Sound.loop(@bgs, lautstaerke(volume))
  end

  def self.bgs_stop
    if defined?(AudioFiles) && @bgs_datei
      AudioFiles.stop(@bgs_datei)
    end
    AudioFiles.stop(@bgs) if defined?(AudioFiles) && @bgs
    Rune::Sound.stop(@bgs) if @bgs
    @bgs = nil
    @bgs_datei = nil
  end

  # Wie bgm_fade: `time` in Millisekunden (XP-Befehl 246).
  def self.bgs_fade(time)
    ziel = @bgs_datei || @bgs
    if defined?(AudioFiles) && ziel && AudioFiles.fade_ms(ziel, time)
      return
    end

    bgs_stop
  end

  # XP 249: ein ME liegt auf dem BGM-Kanal - die laufende Musik verstummt.
  # Automatisch fortgesetzt wird sie nicht (das macht das Script).
  def self.me_play(filename, volume = 100, pitch = 100)
    bgm_stop if @bgm || @bgm_datei
    MapAudio.vergiss(:bgm) if defined?(MapAudio)  # Karte denkt sonst, ihre Musik laeuft noch
    @me.clear
    merke(@me, datei: filename, prozedural: basisname(filename))
    if defined?(AudioFiles) && AudioFiles.play(filename, volume: lautstaerke(volume), pitch: pitch)
      return
    end

    Rune::Sound.play(basisname(filename), lautstaerke(volume))
  end

  def self.se_play(filename, volume = 100, pitch = 100)
    merke(@se, datei: filename, prozedural: basisname(filename))
    if defined?(AudioFiles) && AudioFiles.play(filename, volume: lautstaerke(volume), pitch: pitch)
      return
    end

    Rune::Sound.play(basisname(filename), lautstaerke(volume))
  end

  # XP 251: alle Einmal-Sounds stoppen. Datei-Klänge laufen über AudioFiles
  # (Name = Aufrufname), prozedurale über Rune::Sound (Basisname).
  def self.se_stop
    stoppe_liste(@se)
  end

  def self.me_stop
    stoppe_liste(@me)
  end

  # A8/B-3: XP 249 - ME ausblenden (Scene_Title.command_shutdown). Datei-Klang
  # über AudioFiles.fade_ms, sonst sofort stoppen.
  def self.me_fade(time)
    ziel = @me.first && @me.first[0]
    return if defined?(AudioFiles) && ziel && AudioFiles.fade_ms(ziel, time)

    me_stop
  end

  def self.stoppe_liste(liste)
    liste.each do |eintrag|
      datei, prozedural = eintrag
      gestoppt = defined?(AudioFiles) && datei && AudioFiles.stop(datei)
      next if gestoppt

      Rune::Sound.stop(prozedural) if defined?(Rune::Sound) && Rune::Sound.respond_to?(:stop)
    end
    liste.clear
  end
  private_class_method :stoppe_liste

  # Merkt sich einen Einmal-Sound als [Dateiname, prozeduraler Name].
  def self.merke(liste, datei:, prozedural:)
    liste << [datei.to_s, prozedural]
    liste.shift while liste.size > MAX_EINMAL
    liste
  end
  private_class_method :merke

  # A4: Abspielposition der Kanäle in SAMPLES (RGSS Audio.bgm_pos). Ohne
  # Datei-Klang ist das 0 - prozedurale Klänge haben keine Datei-Position.
  # me_pos/se_pos lesen den zuletzt gestarteten Einmal-Sound des Kanals.
  def self.bgm_pos
    kanal_position(@bgm_datei || @bgm)
  end

  def self.bgs_pos
    kanal_position(@bgs_datei || @bgs)
  end

  def self.me_pos
    eintrag = @me.last
    eintrag ? kanal_position(eintrag[0]) : 0
  end

  def self.se_pos
    eintrag = @se.last
    eintrag ? kanal_position(eintrag[0]) : 0
  end

  # A4: Länge des laufenden Musikstücks in Samples (0 = unbekannt). Zusammen
  # mit bgm_pos ergibt das den Fortschritt, den ein Script anzeigen kann.
  def self.bgm_laenge
    return 0 unless defined?(AudioFiles) && AudioFiles.respond_to?(:laenge)

    AudioFiles.laenge(@bgm_datei || @bgm).to_i
  end

  def self.kanal_position(name)
    return 0 if name.nil? || name.to_s.empty?
    return 0 unless defined?(AudioFiles) && AudioFiles.respond_to?(:position)

    AudioFiles.position(name).to_i
  end
  private_class_method :kanal_position

  def self.basisname(filename)
    File.basename(filename.to_s).sub(/\.[^.]*/, '')
  end
  private_class_method :basisname

  def self.lautstaerke(volume)
    (volume.to_f / 100.0).clamp(0.0, 1.0)
  end
  private_class_method :lautstaerke
end

# ============================================================================
#  load_data / save_data (RGSS1) - hier JSON-basiert (siehe Kopfdoku).
# ============================================================================

def save_data(obj, filename)
  File.write(filename.to_s, JSON.pretty_generate(obj) + "\n", encoding: 'UTF-8')
  true
end

# A8/B-3: Top-Level-Namen der durch Wrapper ersetzten XP-Klassen (000-004).
# Die XP-Szenen (Scene_Title.command_new_game) erzeugen sie wie in XP
# ($game_temp = Game_Temp.new); sie zeigen auf die live an GameState
# gekoppelten S2-Wrapper, nicht auf XPs reine Speicher-Arrays.
Game_Temp         = RGSS::GameTemp         unless Object.const_defined?(:Game_Temp)
Game_System       = RGSS::GameSystem       unless Object.const_defined?(:Game_System)
Game_Switches     = RGSS::GameSwitches     unless Object.const_defined?(:Game_Switches)
Game_Variables    = RGSS::GameVariables    unless Object.const_defined?(:Game_Variables)
Game_SelfSwitches = RGSS::GameSelfSwitches unless Object.const_defined?(:Game_SelfSwitches)

def load_data(filename)
  # A8/B-1: XP-Karten ("Data/Map###.rxdata") liefert Rune3D als adaptierte
  # JSON-Karte (RPG::Map). Die 3D-Welt (Game.map) bleibt die Quelle der
  # Wahrheit; die Nummer wird auf die aktive Karte abgebildet.
  name = File.basename(filename.to_s)
  if name =~ /\AMap(\d+)\.rxdata\z/i
    karte = defined?(Game) && Game.respond_to?(:map) ? Game.map : nil
    db = defined?(Database) && Database.respond_to?(:database) ? Database.database : {}
    return RPG.map_from_json(karte || {}, db)
  end
  # A8/B-3: XP-Datenbankdateien (Data/Actors.rxdata, Data/System.rxdata ...)
  # liefert der A1-Adapter als RPG::*-Objekte, damit die XP-Szenen wie in XP
  # laden können ($data_actors = load_data("Data/Actors.rxdata")).
  if name =~ /\A(\w+)\.rxdata\z/i && RGSS::DATEN_DATEIEN.key?(Regexp.last_match(1))
    return RGSS.daten_aus_datei(Regexp.last_match(1))
  end
  return nil unless File.exist?(filename.to_s)

  JSON.parse(File.read(filename.to_s, encoding: 'UTF-8'))
rescue StandardError => e
  Rune::Log.error("load_data('#{filename}'): #{e.message}")
  nil
end
