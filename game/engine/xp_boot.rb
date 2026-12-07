#encoding: utf-8
# ============================================================================
#  XP-Boot (ROADMAP A8 / Schritt B-1): die XP-Defaultscripts 005-022
#  (Game_Screen ... Game_Player) werden in den Engine-Prozess geladen und an
#  die C++-3D-/GameState-API gekoppelt - statt der bisherigen RGSS::Game*-
#  Wrapper aus rgss.rb.
#
#  Zielarchitektur (A0): Die Spiellogik steht in den RGSS-Defaultscripts
#  (Script-Editor F11), nur für 3D umgeschrieben. C++ liefert das 3D-Backend
#  (Rune::Player/Kamera/Terrain) und die RGSS-Laufzeit; die Engine-Module
#  Party/Game/Passage/Weather sind die Backend-Anbindung.
#
#  Zwei Gruppen:
#    - Reine Spiellogik (Game_Battler/Actor/Enemy/Troop/Actors/BattleAction/
#      Picture/CommonEvent/Screen) läuft unverändert auf dem A1-Datenmodell
#      ($data_*) und der A3-Grafiklaufzeit.
#    - 3D-/Backend-gekoppelte Klassen (Game_Party/Game_Player/Game_Map/
#      Game_Screen) werden hier per Brücke an Party/Game/Rune::Player/
#      Passage/Weather gebunden. Die Brücken ersetzen die alten Wrapper und
#      halten deren Vertrag (String-IDs UND XP-Integer-Indizes).
#
#  Die Karten-Sicht liefert RPG.map_from_json (rgss_data.rb) + load_data,
#  damit Game_Map#setup wie in XP funktioniert. Die 3D-Welt bleibt die
#  Quelle der Wahrheit.
#
#  Kopflos testbar: ruby -I game/engine tools/xp_boot_test.rb
# ============================================================================

require 'json'      # scripts.json als Laufzeitquelle der Game_*-Skripte
require 'rgss_data' # A1: RPG::* / Color / Table / RPG.map_from_json
require 'graphics'  # A3: Tone/Color (Game_Screen#initialize braucht Tone)

module XPBoot
  DIR_NAME = 'XP-Defaultscript'.freeze
  # Game_Screen (005) bis Game_Player (022) - die Spielobjekte.
  GAME_SCRIPTS = (5..22).to_a.freeze
  # Meter Höhenunterschied, die ein Schritt überwindet (passable?-Brücke).
  MAX_STUFE = 1.2

  @loaded = false

  module_function

  def loaded? = @loaded

  # Lädt die Klassenrümpfe in den Top-Level (echte XP-Klassen ::Game_*).
  # Idempotent; die Brücken werden danach einmal eingespielt. Liefert false,
  # wenn keine Quelle die Game_*-Skripte vollständig enthält - dann nutzt
  # RGSS.setup die RGSS::Game*-Wrapper weiter (Spiel bootet trotzdem).
  def load!(root = Rune::ROOT)
    return true if @loaded

    quellen = script_sources(root)
    return false if quellen.empty?

    quellen.each { |name, code| TOPLEVEL_BINDING.eval(code, name, 1) }
    @loaded = true
    bridges!
    Rune::Log.info('XP-Boot: Game_* Defaultscripts 005-022 geladen (B-1)') if defined?(Rune::Log)
    load_interpreter!(root)   # B-2: XP::Interpreter (063-069)
    load_scenes!(root)        # B-3: XP::Scene_* (023-062 + 070-088)
    # S8: die XP-Kampfszene auf den 3D-Kampf der Engine binden. Direkt nach den
    # Defaults und VOR Scripts.run_startup - Projekt-Overrides gewinnen danach.
    XPBattleBridge.install! if defined?(XPBattleBridge)
    # Laden/Namenseingabe ebenso: Ablauf und Fenster aus den XP-Szenen.
    XPDialogBridge.install! if defined?(XPDialogBridge)
    # Ingame in 100 % RGSS: Bewegung und Kartenlogik aus den Defaultscripts
    # (Game_Player -> Engine-Physik, XP::Scene_Map -> Engine#update_map_step).
    XPIngameBridge.install! if defined?(XPIngameBridge)
    # Menü/Speichern/Laden über die XP-Fenster (Game_FileSystem bleibt Engine).
    XPMenuBridge.install! if defined?(XPMenuBridge)
    true
  end

  # Die Game_*-Skripte (005-022) als [[name, code], ...] aus der besten Quelle:
  #   1. scripts.json des Projekts (xp_default-Einträge - editierbar im F11-
  #      Editor und im gepackten Spiel vorhanden, wie XP Scripts.rxdata).
  #   2. XP-Defaultscript/ im Repo (Entwicklung/Tests, die kanonische Quelle).
  # Leer, wenn keine Quelle alle 18 Skripte liefert (dann Wrapper-Fallback).
  def script_sources(root)
    aus_json = sources_aus_scripts_json
    return aus_json if aus_json.size == GAME_SCRIPTS.size

    aus_dir = sources_aus_dir(root)
    return aus_dir if aus_dir.size == GAME_SCRIPTS.size

    []
  end

  def sources_aus_scripts_json
    return [] unless defined?(::Database) && ::Database.respond_to?(:root)

    pfad = File.join(::Database.root.to_s, 'scripts.json')
    return [] unless File.exist?(pfad)

    doc = JSON.parse(File.read(pfad, encoding: 'UTF-8'))
    liste = doc.is_a?(Array) ? doc : (doc['scripts'] || [])
    nach_nummer = {}
    liste.each do |h|
      next unless h.is_a?(Hash) && h.key?('xp_default')

      n = h['xp_default'].to_s.to_i
      nach_nummer[n] = [h['name'].to_s, h['code'].to_s] if GAME_SCRIPTS.include?(n)
    end
    GAME_SCRIPTS.filter_map { |n| nach_nummer[n] }
  rescue StandardError
    []
  end

  def sources_aus_dir(root)
    GAME_SCRIPTS.filter_map do |n|
      datei = Dir[File.join(root, DIR_NAME, format('%03d', n) + ' - *.rb')].first
      next unless datei

      [File.basename(datei), File.read(datei, encoding: 'UTF-8')]
    end
  end

  # Besetzt die $game_*-Globalen mit den echten XP-Klassen. load_data_globals
  # muss vorher gelaufen sein (setup_starting_members liest $data_system).
  def setup!
    $game_actors = Game_Actors.new
    $game_party = Game_Party.new
    $game_party.setup_starting_members
    $game_troop = Game_Troop.new
    $game_player = Game_Player.new
    $game_map = Game_Map.new
    $game_screen = Game_Screen.new
    true
  end

  # --------------------------------------------------------------------------
  #  3D-/Backend-Brücken. Sie ersetzen die RGSS::Game*-Wrapper und koppeln die
  #  XP-Klassen an das C++-Backend. Reine XP-Logik bleibt unberührt.
  # --------------------------------------------------------------------------
  def bridges!
    party_bridge!
    player_bridge!
    map_bridge!
    screen_bridge!
    picture_bridge!
    troop_bridge!
    figure_bridge!
    actor_bridge!
  end

  # S8: XP-Helden-API auf Party::Actor (siehe XPActor). Additiv - vorhandene
  # Felder und Projekt-Erweiterungen behalten den Vortritt.
  def actor_bridge!
    return false unless defined?(::Party) && ::Party.const_defined?(:Actor)

    ::Party::Actor.include(XPActor)
    true
  end

  # S8: XP::Spriteset_Map baut für jedes Ereignis aus `$game_map.events` einen
  # Sprite_Character. Das sind Rune3D-Figuren (Event/Npc), keine XP
  # Game_Event - ihnen fehlte die XP-Lese-API (tile_id/character_name/
  # screen_x/...), der Sprite lief in NoMethodError.
  #
  # Bewusste Abweichung (A10/A2): die Engine zeichnet die Figuren in 3D. Der
  # 2D-Sprite bleibt darum unsichtbar (transparent, kein Charset, keine
  # Kachel) - er existiert nur, damit der XP-Spielablauf unverändert läuft.
  # Vorhandene Methoden werden NICHT überschrieben: eine Figur oder ein
  # Projekt-Skript, das eigene Werte liefert, behält sie.
  def figure_bridge!
    klassen = []
    klassen << ::Event if defined?(::Event)
    klassen << ::Npc if defined?(::Npc)
    klassen.each do |klasse|
      klasse.include(FigureSprite) if klasse.respond_to?(:include)
    end
    true
  end

  # S8: Die XP-Menü-/Status-Fenster lesen `$game_party.actors` mit der XP-API
  # (maxhp/sp/str/pdef/exp_s/character_name/...). Das sind Rune3D-Helden
  # (Party::Actor), keine XP Game_Actor - ohne diese Namen lief
  # XP::Scene_Menu in NoMethodError.
  #
  # Eine Quelle: alle Namen lesen dieselben Party-Felder, es entsteht keine
  # zweite HP/EXP-Wahrheit. Die abgeleiteten Kampfwerte rechnet Combat wie im
  # Kampf (Operands.kampfwert), nicht eine eigene Formel.
  #
  # `include` statt `prepend`: vorhandene Felder/Methoden von Party::Actor
  # (hp, mp, atk, level, exp, skills, ...) und Projekt-Erweiterungen gewinnen.
  # Darum zeigt `atk` den Rune3D-Grundwert; die XP-Sicht liefert str/pdef/mdef.
  module XPActor
    def maxhp = max_hp
    def maxsp = max_mp
    def sp = mp

    def sp=(wert)
      self.mp = wert
    end

    # Grafik: Rune3D nutzt Schlüssel statt XP-Dateinamen. Ein leerer Schlüssel
    # ergibt ein leeres Bitmap - die Engine zeichnet Gesichter prozedural (A10).
    def character_name = character_key.to_s
    def character_hue = 0
    def battler_name = battler_key.to_s
    def battler_hue = 0
    def class_name = klass.to_s

    def set_graphic(name, _hue, battler, _battler_hue)
      self.character_key = name.to_s
      self.battler_key = battler.to_s
    end

    def exp_s = exp.to_i.to_s
    def next_exp_s = next_exp.to_i.to_s

    def next_rest_exp_s
      [next_exp.to_i - exp.to_i, 0].max.to_s
    end

    # EXP-Kurve/Levels aus der Datenbank, mit den XP-Vorgaben wenn sie fehlt.
    def exp_basis = xp_helden_feld('exp_basis', 30)
    def exp_inflation = xp_helden_feld('exp_inflation', 30)
    def initial_level = xp_helden_feld('initial_level', 1)
    def final_level = xp_helden_feld('final_level', 99)

    def xp_helden_feld(feld, vorgabe)
      return vorgabe unless defined?(::Party) && ::Party.respond_to?(:actor_def)

      defi = ::Party.actor_def(id)
      wert = defi.is_a?(Hash) ? defi[feld] : nil
      wert.nil? ? vorgabe : wert.to_i
    end

    # XP Game_Party/Game_Battler fragen diese Zustände ab.
    def exist? = true
    def hp0? = hp.to_i <= 0
    def inputable? = hp.to_i.positive? && !xp_zustand_blockiert?
    def cant_get_exp? = hp0?
    def current_action = nil
    def equip_fix? = xp_helden_feld('equip_fix', 0) != 0

    def slip_damage?
      states.any? { |s| xp_zustand_feld(s[:id], 'slip_damage') }
    end

    def remove_states_battle
      states.reject! { |s| xp_zustand_feld(s[:id], 'battle_only') }
      true
    end

    def xp_zustand_feld(zustand, feld)
      return nil unless defined?(::Party) && ::Party.respond_to?(:state_def)

      defi = ::Party.state_def(zustand)
      defi.is_a?(Hash) ? defi[feld] : nil
    end

    # XP: ein Zustand mit "restriction" >= 1 nimmt die Eingabe (Handlung).
    def xp_zustand_blockiert?
      states.any? { |s| xp_zustand_feld(s[:id], 'restriction').to_i.positive? }
    end

    # XP-Kampfwerte über dieselbe Rechnung wie im Kampf.
    %w[str dex int pdef mdef eva].each do |feld|
      define_method(feld) do
        next 0 unless defined?(::Operands) && ::Operands.respond_to?(:kampfwert)

        ::Operands.kampfwert(self, feld).to_i
      end
    end

    # Ausrüstung in XP-Sicht: Integer-Indizes in $data_weapons/$data_armors,
    # 0 = leerer Platz. Rune3D führt String-IDs in drei Plätzen (weapon/armor/
    # accessory), XP hat vier Rüstungsplätze nach `kind` (0 Schild, 1 Helm,
    # 2 Körper, 3 Accessoire). Schild/Helm/Körper teilen sich den Rune3D-Platz
    # 'armor' - darum liefert armorN_id nur dann eine ID, wenn das angelegte
    # Stück auch wirklich diesen kind hat. Sonst stünde ein Umhang unter
    # "Schild" und Window_EquipRight zeigte falsche Namen.
    def weapon_id
      xp_ausruestung_index(:weapons, (equipment || {})['weapon'])
    end

    def armor1_id = xp_ruestung_id(0)
    def armor2_id = xp_ruestung_id(1)
    def armor3_id = xp_ruestung_id(2)
    def armor4_id = xp_ruestung_id(3)

    # XP: equip(0, weapon_id), equip(1..4, armor_id). Nimmt den XP-Index oder
    # eine Rune3D-String-ID (Projekt-Code), 0/nil/"" zieht den Platz aus.
    def equip(typ, id)
      nr = typ.to_i
      return false unless nr.between?(0, 4)

      sammlung = nr.zero? ? :weapons : :armors
      platz = if nr.zero?
                'weapon'
              else
                nr == 4 ? 'accessory' : 'armor'
              end
      self.equipment ||= {}
      # Leer ist nil/0/"" - nicht eine String-ID wie 'schwert' (deren to_i 0 ist).
      leer = id.nil? || id == 0 || id.to_s.empty?
      equipment[platz] = leer ? nil : (xp_ausruestung_key(sammlung, id) || id.to_s)
      true
    end

    # XP: kann dieser Held das Stück anlegen? Eine Quelle - die Klassen-
    # einschränkung steht in Party.equipment_allowed? (database.json classes),
    # der Platz in Party.armor_slot. XP prüft weapon_set/armor_set; der Adapter
    # füllt beide aus derselben Liste, darum entscheidet hier die Engine.
    def equippable?(item)
      return false if item.nil?
      return true unless defined?(::Party) && ::Party.respond_to?(:equipment_allowed?)

      if defined?(::RPG::Weapon) && item.is_a?(::RPG::Weapon)
        defi = ::Party.equipment_def('weapons', item.id)
        return false unless defi

        ::Party.equipment_allowed?(self, 'weapons', defi)
      elsif defined?(::RPG::Armor) && item.is_a?(::RPG::Armor)
        defi = ::Party.equipment_def('armors', item.id)
        return false unless defi

        ::Party.equipment_allowed?(self, 'armors', defi)
      else
        # Items sind keine Ausrüstung; XP ruft equippable? nur für Waffen/
        # Rüstungen auf. Ein eigenes Objekt (Projekt-Code) bleibt erlaubt.
        true
      end
    end

    # String-ID -> XP-Index (0, wenn es sie nicht gibt).
    def xp_ausruestung_index(sammlung, schluessel)
      return 0 if schluessel.nil? || schluessel.to_s.empty?
      return schluessel if schluessel.is_a?(Integer)
      return 0 unless defined?(::RGSS) && ::RGSS.respond_to?(:data_id)

      ::RGSS.data_id(sammlung, schluessel).to_i
    end

    # XP-Index oder String-ID -> Rune3D-String-ID.
    def xp_ausruestung_key(sammlung, id)
      return nil unless defined?(::RGSS) && ::RGSS.respond_to?(:data_key)

      ::RGSS.data_key(sammlung, id.is_a?(Integer) ? id : id.to_s)
    end

    # Angelegtes Stück des XP-Rüstungsplatzes kind (0..3), sonst 0.
    def xp_ruestung_id(kind)
      platz = kind == 3 ? 'accessory' : 'armor'
      schluessel = (equipment || {})[platz]
      return 0 if schluessel.nil? || schluessel.to_s.empty?
      return 0 unless defined?(::Party) && ::Party.respond_to?(:equipment_def)

      defi = ::Party.equipment_def('armors', schluessel)
      return 0 unless defi

      angelegt = ::RPG::Adapter::ARMOR_KIND[defi['slot'].to_s.strip.downcase] || 2
      angelegt = defi['kind'] if defi['kind'].is_a?(Integer)
      return 0 unless angelegt == kind

      xp_ausruestung_index(:armors, schluessel)
    end

    def skill_learn?(id) = skills.include?(id)

    def skill_can_use?(id)
      return false unless skill_learn?(id)

      defi = defined?(::Party) && ::Party.respond_to?(:skill_def) ? ::Party.skill_def(id) : nil
      kosten = defi.is_a?(Hash) ? (defi['sp_cost'] || defi['mp_cost'] || 0).to_i : 0
      hp.to_i.positive? && mp.to_i >= kosten
    end

    def add_state(id, _force = false)
      return false if state?(id)

      states << { id: id.to_s, turns: 0 }
      true
    end

    def remove_state(id)
      states.reject! { |s| s[:id] == id.to_s }
      true
    end

    def recover_all
      self.hp = max_hp
      self.mp = max_mp
      states.clear
      true
    end

    def dead? = hp.to_i <= 0

    # Kampfszene-Positionen: die Engine zeichnet den 3D-Kampf (A10).
    def screen_x = 0
    def screen_y = 0
  end

  # Lese-API eines XP Game_Character, soweit Sprite_Character sie braucht.
  module FigureSprite
    def tile_id = 0
    def character_name = ''
    def character_hue = 0
    def transparent = true
    def pattern = 0
    def direction = 2
    def screen_x = 0
    def screen_y = 0
    def screen_z(_character_height = 0) = 0
    def opacity = 255
    def blend_type = 0
    def bush_depth = 0
    def animation_id = 0

    def animation_id=(_id); end
  end

  # A2: $game_troop liest den laufenden Kampf aus Battle (eine Quelle für
  # Gegner, Runden und Ergebnis). XP würde seine eigenen Game_Enemy-Objekte
  # bauen - die kennt das Rune3D-Kampfsystem nicht. Die Leser bleiben XP-
  # Namen, dazu kommen die Rune3D-Bequemen (size/exist?/dead?/turn_count).
  def troop_bridge!
    return unless defined?(Game_Troop)

    Game_Troop.class_eval do
      # Läuft ein Rune3D-Kampf, sind dessen Gegner die Wahrheit. Sonst
      # bleibt XP's eigene Liste (setup baut sie aus $data_troops, B-1).
      alias_method :xp_enemies, :enemies
      def enemies
        XPBoot.kampf_laeuft? ? Battle.enemies : xp_enemies
      end

      def members = enemies
      def size = enemies.size
      def empty? = enemies.empty?
      def exist? = enemies.any? { |e| !e.dead? }
      def dead? = enemies.all?(&:dead?)
      def [](index) = enemies[index.to_i]
      def turn_count = XPBoot.kampf_laeuft? ? Battle.turn.to_i : 0

      def troop_id
        defined?($game_temp) && $game_temp ? $game_temp.battle_troop_id : 0
      end
    end
  end

  # Läuft der Rune3D-Kampf? (Guard für kopflose Tests ohne Battle.)
  def kampf_laeuft?
    defined?(Battle) && Battle.respond_to?(:active?) && Battle.active?
  end

  # A2: XP Game_Picture hält seinen Zustand selbst und braucht Sprite_Picture
  # zum Zeichnen - das gibt es in Rune3D nicht. Die Schreiber gehen darum an
  # das Bild-Backend (Pictures), die Leser lesen den echten Stand zurück.
  def picture_bridge!
    return unless defined?(Game_Picture)

    Game_Picture.class_eval do
      def a2_stand
        defined?(Pictures) && Pictures.respond_to?(:get) ? Pictures.get(@number.to_i) : nil
      end

      def name
        s = a2_stand
        s ? File.basename(s[:datei].to_s, '.*') : @name.to_s
      end

      def x = a2_stand ? a2_stand[:x].to_f : @x.to_f
      def y = a2_stand ? a2_stand[:y].to_f : @y.to_f
      def zoom_x = a2_stand ? a2_stand[:zoom_x].to_f : @zoom_x.to_f
      def zoom_y = a2_stand ? a2_stand[:zoom_y].to_f : @zoom_y.to_f
      def opacity = a2_stand ? a2_stand[:opacity].to_i : @opacity.to_i
      def blend_type = a2_stand ? a2_stand[:blend].to_i : @blend_type.to_i
      def angle = a2_stand ? a2_stand[:angle].to_f : @angle.to_f
      def origin = a2_stand ? a2_stand[:origin].to_i : @origin.to_i

      # XP-Tone-Objekt aus dem Backend-Hash (Pictures führt r/g/b/gray).
      def tone
        s = a2_stand
        return @tone unless s && defined?(Tone)

        w = s[:tone]
        Tone.new(w[:r], w[:g], w[:b], w[:gray])
      end

      def show(name, origin, x, y, zoom_x, zoom_y, opacity, blend_type)
        @number = @number.to_i
        return false unless defined?(Pictures)

        Pictures.show(@number, name.to_s, x: x, y: y, zoom_x: zoom_x, zoom_y: zoom_y,
                      opacity: opacity, blend: blend_type, origin: origin)
      end

      def move(duration, origin, x, y, zoom_x, zoom_y, opacity, blend_type)
        return false unless defined?(Pictures)

        Pictures.move(@number.to_i, x: x, y: y, zoom_x: zoom_x, zoom_y: zoom_y,
                      opacity: opacity, blend: blend_type, origin: origin,
                      frames: duration.to_i)
      end

      def rotate(speed)
        return false unless defined?(Pictures)

        Pictures.rotate(@number.to_i, speed: speed)
      end

      def start_tone_change(tone, duration)
        return false unless defined?(Pictures)

        werte = if tone.respond_to?(:red)
                  { r: tone.red, g: tone.green, b: tone.blue, gray: tone.gray }
                else
                  r, g, b, gray = Array(tone)
                  { r: r, g: g, b: b, gray: gray }
                end
        Pictures.tint(@number.to_i, tone: werte.transform_values { |v| v.to_i },
                      frames: duration.to_i)
      end

      def erase
        return false unless defined?(Pictures)

        Pictures.erase(@number.to_i)
      end

      # Der Übergang läuft in Pictures.update (Game.update treibt es).
      def update; end
    end
  end

  # $game_party: Gold/Items/Helden/Schritte liegen im Backend (Party, an
  # GameState/C++ gekoppelt). XP-Integer-Indizes werden über RGSS.data_key
  # auf die Rune3D-String-IDs übersetzt; String-IDs gehen direkt durch.
  def party_bridge!
    Game_Party.class_eval do
      def gold = Party.gold
      def gain_gold(amount) = Party.add_gold(amount.to_i)
      def lose_gold(amount) = Party.add_gold(-amount.to_i)

      def actors = Party.actors
      def steps = Party.steps
      def increase_steps = Party.increase_steps

      def items = Party.items
      def item_number(name) = Party.item_count(item_key(name))
      def item_count(name) = Party.item_count(item_key(name))
      def gain_item(name, count = 1) = Party.add_item(item_key(name), count.to_i)
      def lose_item(name, count = 1) = Party.take_item(item_key(name), count.to_i)

      def use_item(name, target_id = nil, target: target_id)
        Party.use_item(item_key(name), target: target)
      end

      def skills(actor) = Party.skills(actor)
      def learn_skill(actor, skill_id) = Party.learn_skill(actor, skill_id.to_s)
      def forget_skill(actor, skill_id) = Party.forget_skill(actor, skill_id.to_s)

      # A2: Ausrüstungsbestand wie XP (Hash {id => Anzahl}, gain/lose).
      def weapons = Party.equipment_stock('weapons')
      def armors = Party.equipment_stock('armors')

      def weapon_number(id, include_equipment: false)
        Party.equipment_count('weapons', equipment_key(:weapons, id),
                              include_equipment: include_equipment)
      end

      def armor_number(id, include_equipment: false)
        Party.equipment_count('armors', equipment_key(:armors, id),
                              include_equipment: include_equipment)
      end

      def gain_weapon(id, count = 1)
        Party.change_equipment_stock('weapons', equipment_key(:weapons, id), count.to_i)
      end

      def lose_weapon(id, count = 1)
        Party.change_equipment_stock('weapons', equipment_key(:weapons, id), count.to_i,
                                     operation: 'subtract')
      end

      def gain_armor(id, count = 1)
        Party.change_equipment_stock('armors', equipment_key(:armors, id), count.to_i)
      end

      def lose_armor(id, count = 1)
        Party.change_equipment_stock('armors', equipment_key(:armors, id), count.to_i,
                                     operation: 'subtract')
      end

      # Rune3D-Zusatz (kein RGSS): ganze Party heilen, wie der heal-Befehl.
      def heal_all(amount = 0) = Party.heal_all(amount.to_i)

      # XP ruft das pro Schritt auf; Rune3D hat keinen Kachel-Slip-Damage
      # (Gift-Schaden läuft über das Backend/State-System).
      def check_map_slip_damage; end

      private

      # XP-Integer-Index -> Rune3D-String-ID; String bleibt unverändert.
      def item_key(name)
        return name.to_s unless name.is_a?(Integer)

        RGSS.data_key(:items, name) || name.to_s
      end

      # A2: dasselbe für Waffen/Rüstungen (XP 127/128 nutzen Indizes).
      def equipment_key(sammlung, id)
        return id.to_s unless id.is_a?(Integer)

        RGSS.data_key(sammlung, id) || id.to_s
      end
    end
  end

  # A2: Unter dieser Strecke (Meter) gilt der Spieler als stehend.
  A2_BEWEGUNG_MIN = 0.0001
  # A2: XP-Richtung -> Schritt in der Kartenebene (x/z), eine Kachel = 1 m.
  RICHTUNG_SCHRITT = { 2 => [0, 1], 4 => [-1, 0], 6 => [1, 0], 8 => [0, -1] }.freeze

  # $game_player: Position/Bewegung in 3D über Rune::Player; Schritt-/
  # Encounter-Zähler sind reine XP-Logik. XP-y ist die Kartenebene (= Welt-z),
  # nicht die Welthöhe (wie im alten Wrapper, F6).
  def player_bridge!
    Game_Player.class_eval do
      def position = Rune::Player.position
      def x = Rune::Player.position[0]
      def y = Rune::Player.position[2]
      def z = Rune::Player.position[2]

      def moveto(x, z, yaw: Math::PI)
        Rune::Player.teleport(x.to_f, Game.gy(x.to_f, z.to_f) + 0.2, z.to_f)
        Game.reset_step_tracking if Game.respond_to?(:reset_step_tracking)
        Rune::Camera.yaw = yaw.to_f
      end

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
        Party.increase_steps if defined?(Party) && !move_route_forcing
      end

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

      def move_route_forcing
        return false unless defined?(Mover) && Mover.respond_to?(:routes)

        Mover.routes.any?(&:spieler)
      end

      # A2: Bewegungsstatus echt (Route läuft immer, sonst zählt die
      # Strecke zwischen zwei update-Aufrufen - die Engine treibt die Physik).
      def moving?
        return true if move_route_forcing

        @a2_moving == true
      end

      # A2: Bildschirmkoordinaten wie XP; die Kamera folgt dem Spieler,
      # Characters rechnet dieselbe Projektion für alle Figuren.
      def screen_x
        defined?(Characters) ? Characters.wert(:spieler, 'screen_x').to_i : Graphics.width / 2
      end

      def screen_y
        defined?(Characters) ? Characters.wert(:spieler, 'screen_y').to_i : Graphics.height / 2
      end

      # A2: Geländewert = Bodenhöhe (Rune3D hat keine Kachelnummern, A10).
      def terrain_tag
        defined?(Characters) ? Characters.wert(:spieler, 'terrain_id').to_i : 0
      end

      def center(_x = nil, _y = nil); end

      def update
        pos = Rune::Player.position
        if @a2_letzte_position
          dx = pos[0].to_f - @a2_letzte_position[0]
          dz = pos[2].to_f - @a2_letzte_position[2]
          @a2_moving = Math.sqrt((dx * dx) + (dz * dz)) > XPBoot::A2_BEWEGUNG_MIN
        end
        @a2_letzte_position = [pos[0].to_f, pos[1].to_f, pos[2].to_f]
        nil
      end

      def refresh; end

      def make_encounter_count
        n = ($game_map && $game_map.encounter_step) || 30
        n = 30 if n <= 0
        @encounter_count = rand(n) + rand(n) + 1
      end

      def decrease_encounter_count
        return if @encounter_count.nil? || @encounter_count <= 0

        @encounter_count -= 1
      end

      # Passierbarkeit in 3D: Kartengrenzen, Block-Zonen/Hindernisse (Passage)
      # und Geländestufe. Richtungen 2=+z, 4=-x, 6=+x, 8=-z.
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

        if $game_map
          w = $game_map.width
          h = $game_map.height
          return false if (w > 0 && (tx < 0 || tx > w)) || (h > 0 && (tz < 0 || tz > h))
          return false if defined?(Passage) && Passage.blockiert?(tx, tz)
        end

        px, _py, pz = Rune::Player.position
        (Game.gy(tx, tz) - Game.gy(px, pz)).abs <= MAX_STUFE
      end
    end
  end

  # $game_map: die live Karte aus Game (3D-Terrain, Events in Weltmetern).
  # Game_Map#setup steht über load_data/RPG.map_from_json zusätzlich bereit.
  def map_bridge!
    Game_Map.class_eval do
      def map_id = Game.map_id
      def display_name = (Game.map || {})['name']

      def events
        liste = Game.respond_to?(:events) ? Game.events : []
        liste.each_with_object({}) { |e, h| h[e.id] = e }
      end

      def npcs = Game.respond_to?(:npcs) ? Game.npcs : []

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

      def valid?(x, z)
        w = width
        h = height
        return false if (w > 0 && (x.to_f < 0 || x.to_f > w)) ||
                        (h > 0 && (z.to_f < 0 || z.to_f > h))

        true
      end

      def blocked_zones = Passage.zonen
      def blocked?(x, z) = Passage.zone?(x, z)
      def hindernis?(x, z) = Passage.hindernis?(x, z)

      # A2: XP Game_Map#passable? liest Kachel-IDs und fragt jedes Event nach
      # tile_id - Rune3D-Figuren haben keine Kacheln (NoMethodError). Die
      # 3D-Passage entscheidet: Kartengrenze, Blockzonen/Hindernisse.
      # d = 2/4/6/8 (unten/links/rechts/oben), 0 = nur das Feld selbst.
      def passable?(x, z, d = 0)
        dx, dz = XPBoot::RICHTUNG_SCHRITT[d.to_i] || [0, 0]
        nx = x.to_f + dx
        nz = z.to_f + dz
        return false unless valid?(nx, nz)
        return true unless defined?(Passage)

        !Passage.blockiert?(nx, nz)
      end

      # A2: keine Kachelnummern in 3D - der Geländewert ist die Bodenhöhe.
      def tile_id(_x, _z, _layer = 0) = 0

      def terrain_tag(x, z)
        defined?(Game) && Game.respond_to?(:gy) ? Game.gy(x.to_f, z.to_f).to_f.round : 0
      end

      def encounter_list
        enc = (Game.map || {})['encounters']
        return [] unless enc.is_a?(Hash)

        troops = enc['troops']
        return [] unless troops.is_a?(Array)

        troops.select { |t| t.is_a?(String) && !t.strip.empty? }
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
    Game_Map.prepend(BlankMap)
  end

  # S8: Eine Rune3D-Karte kommt aus JSON, nicht aus Data/MapXXX.rxdata. XP
  # Game_Map#setup füllt die 2D-Felder (Tileset/Panorama/Nebel) aus
  # $data_tilesets - ohne rxdata blieben sie nil und XP::Spriteset_Map rechnete
  # mit nil (`autotile_names[i]`, `display_x / 4`, `fog_zoom / 100.0`).
  #
  # Die Brücke setzt darum EINMAL bei der Erzeugung die XP-Blank-Werte. Die
  # Leser bleiben die XP-Originale (attr_accessor/def data), setup mit rxdata
  # und Projekt-Code überschreiben die Werte danach ganz normal - `||=` lässt
  # einem Entwickler-Initializer den Vortritt. Das 3D-Terrain zeichnet weiter
  # die Engine; der Tilemap-Adapter ist ein No-Op (A10).
  module BlankMap
    def initialize(*args)
      super
      return unless @map.nil?

      @map = RPG::Map.new
      kacheln = RPG::Tileset.new
      %i[tileset_name autotile_names panorama_name panorama_hue fog_name fog_hue
         fog_opacity fog_blend_type fog_zoom fog_sx fog_sy battleback_name
         passages priorities terrain_tags].each do |feld|
        if instance_variable_get(:"@#{feld}").nil?
          instance_variable_set(:"@#{feld}", kacheln.public_send(feld))
        end
      end
      # Nebel-Übergang und Scroll-Zustand: XP Game_Map#update rechnet damit
      # jeden Frame (@scroll_rest > 0, @fog_tone_duration). Gemeinsame Events
      # fährt die Engine (CommonEvents), darum hier leer statt doppelt.
      @fog_ox ||= 0
      @fog_oy ||= 0
      @fog_tone ||= Tone.new(0, 0, 0, 0)
      @fog_tone_target ||= Tone.new(0, 0, 0, 0)
      @fog_tone_duration ||= 0
      @fog_opacity_duration ||= 0
      @fog_opacity_target ||= 0
      @scroll_direction ||= 2
      @scroll_rest ||= 0
      @scroll_speed ||= 4
      @events ||= {}
      @common_events ||= {}
      @need_refresh = false if @need_refresh.nil?
    end
  end

  # $game_screen: Wetter/Tönung an das Backend (Weather/Game.set_sky). Die
  # XP-Zustände (tone/flash/shake/pictures) und update bleiben XP-Logik.
  def screen_bridge!
    Game_Screen.class_eval do
      def weather(type = 'kein', power = 1.0, duration = 0)
        name = case type
               when 0, nil, 'kein', 'none' then 'kein'
               when 1, 'regen', 'rain'     then 'regen'
               when 2, 'schnee', 'snow'    then 'schnee'
               when 3, 'sturm', 'storm'    then 'schnee'
               else type.to_s
               end
        Weather.set(name, power.to_f)
        @weather_type = type.is_a?(Integer) ? type : 0
        @weather_max = power.to_f
      end

      def weather_type
        case Weather.type
        when 'regen'  then 1
        when 'schnee' then 2
        else 0
        end
      end

      def weather_intensity = Weather.intensity

      # A2: Blitz und Wackeln wirken über ScreenFx (dasselbe Backend wie die
      # Befehle flash/shake). Die XP-Zustände bleiben zusätzlich erhalten,
      # damit Scripts sie lesen können.
      alias_method :xp_start_flash, :start_flash
      def start_flash(color, duration)
        xp_start_flash(color, duration)
        return unless defined?(ScreenFx)

        werte = color.respond_to?(:red) ? [color.red, color.green, color.blue] : Array(color)
        staerke = color.respond_to?(:alpha) ? color.alpha.to_i : ScreenFx::MAX_STAERKE
        ScreenFx.flash(werte, strength: staerke, frames: duration.to_i)
      end

      alias_method :xp_start_shake, :start_shake
      def start_shake(power, speed, duration)
        xp_start_shake(power, speed, duration)
        return unless defined?(ScreenFx)

        ScreenFx.shake(power: power.to_i, speed: speed.to_i, frames: duration.to_i)
      end

      alias_method :xp_start_tone_change, :start_tone_change
      def start_tone_change(tone, duration = 0)
        xp_start_tone_change(tone, duration)
        return unless defined?(Game) && Game.respond_to?(:set_sky)

        werte = if tone.respond_to?(:red) && tone.respond_to?(:gray)
                  [tone.red, tone.green, tone.blue, tone.gray]
                else
                  Array(tone).map(&:to_f)
                end
        Game.set_sky('tone' => (werte + [0.0, 0.0, 0.0, 0.0]).first(4))
      end
    end
  end
end

# load_data(pfad) steht in rgss.rb und kennt seit B-1 den Karten-Fall
# ("Data/Map###.rxdata" -> RPG.map_from_json der aktiven Game.map).

require 'xp_interpreter' # B-2: XP::Interpreter-Lader (erweitert XPBoot)
require 'xp_scenes'      # B-3: XP::Scene_*-Lader + XPSceneBridge (erweitert XPBoot)
# B-6: Ingame-Bruecken. Sie stehen hier und nicht nur in boot.rb, damit
# `XPBoot.load!` ueberall denselben Laufzeitbaum hat - auch in Tests, die nur
# xp_boot laden. Ohne sie liefe XP 045 (Window_SaveFile) ungebremst und
# `Scene_Title` faende eine kaputte Save1.rxdata im Wurzelverzeichnis.
require 'rgss_figure'      # Figur (Tempo/Richtung) aus RGSS
require 'xp_ingame_bridge' # Game_Player/Scene_Map -> Engine-Physik
require 'xp_menu_bridge'   # Menue/Speichern/Laden aus den XP-Fenstern