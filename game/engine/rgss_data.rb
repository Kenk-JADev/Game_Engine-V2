#encoding: utf-8
# ============================================================================
#  RGSS-Datenmodell (Stufe S3 / ROADMAP A1).
#
#  Zielarchitektur A0: Die Spiellogik kommt aus den RGSS-Defaultscripts
#  (XP-Defaultscript/). Diese Skripte lesen ihre Daten aus den $data_*-
#  Globalen als *Objekte* mit Methoden (actor.name, weapon.atk, skill.sp_cost)
#  und greifen mit Integer-Indizes zu ($data_actors[1]). Genau dieses Modell
#  bildet RPG Maker XP in seiner RGSS-Laufzeit ab.
#
#  Hier steht deshalb das kanonische RPG::*-Datenmodell mit den XP-Standard-
#  werten - bewusst als reine Datenklassen, ohne Spiellogik. Die Werte werden
#  aus der Rune3D-Datenbank (JSON statt Marshal) geladen; der Adapter unten
#  (RPG.from_database) übersetzt die Rune3D-Felder verlustfrei in XP-Felder
#  und vergibt 1-basierte Integer-Indizes. Die Quelldaten bleiben unangetastet.
#
#  Table/Color sind RGSS-Werttypen, die das Datenmodell braucht (Parameter-,
#  Element-/State-Ranks-Tabellen, Animations-Blitzfarbe). Die übrige Grafik-
#  Laufzeit (Sprite/Window/Font/Tone/Rect, RPG::Cache) folgt in A3.
# ============================================================================

# RGSS Table: 1-/2-/3-dimensionales Integer-Feld. XP nutzt es für Actor-
# Parameter (6 x 100) und Element-/State-Ranks. [] und []= akzeptieren wie in
# RGSS 1, 2 oder 3 Koordinaten; Zugriffe außerhalb liefern nil bzw. nichts.
class Table
  attr_reader :xsize, :ysize, :zsize

  def initialize(xsize, ysize = 1, zsize = 1)
    @xsize = xsize.to_i
    @ysize = ysize.to_i
    @zsize = zsize.to_i
    @data = Array.new(@xsize * @ysize * @zsize, 0)
  end

  def [](x, y = 0, z = 0)
    return nil if out_of_range?(x, y, z)

    @data[index(x, y, z)]
  end

  # []= nimmt beliebig viele Koordinaten; der letzte Wert ist der Nutzwert.
  def []=(*args)
    value = args.pop
    x = args[0] || 0
    y = args[1] || 0
    z = args[2] || 0
    return value if out_of_range?(x, y, z)

    @data[index(x, y, z)] = value
    value
  end

  # Größe ändern und vorhandene Werte (soweit sie hineinpassen) erhalten.
  def resize(xsize, ysize = 1, zsize = 1)
    xsize = xsize.to_i
    ysize = ysize.to_i
    zsize = zsize.to_i
    neu = Array.new(xsize * ysize * zsize, 0)
    [xsize, @xsize].min.times do |x|
      [ysize, @ysize].min.times do |y|
        [zsize, @zsize].min.times do |z|
          neu[x + y * xsize + z * xsize * ysize] = @data[index(x, y, z)]
        end
      end
    end
    @xsize = xsize
    @ysize = ysize
    @zsize = zsize
    @data = neu
    self
  end

  def to_a
    @data.dup
  end

  def ==(other)
    other.is_a?(Table) && other.xsize == @xsize && other.ysize == @ysize &&
      other.zsize == @zsize && other.to_a == @data
  end

  private

  def index(x, y, z)
    x + y * @xsize + z * @xsize * @ysize
  end

  def out_of_range?(x, y, z)
    x < 0 || x >= @xsize || y < 0 || y >= @ysize || z < 0 || z >= @zsize
  end
end

# RGSS Color: RGBA-Werttyp (0..255). Das Datenmodell braucht ihn für die
# Blitzfarbe von Animations-Timings; die volle Grafik-Nutzung folgt in A3.
class Color
  attr_accessor :red, :green, :blue, :alpha

  def initialize(red = 0, green = 0, blue = 0, alpha = 255)
    @red = red.to_f
    @green = green.to_f
    @blue = blue.to_f
    @alpha = alpha.to_f
  end

  def set(red, green = 0, blue = 0, alpha = 255)
    @red = red.to_f
    @green = green.to_f
    @blue = blue.to_f
    @alpha = alpha.to_f
    self
  end

  def ==(other)
    other.is_a?(Color) && other.red == @red && other.green == @green &&
      other.blue == @blue && other.alpha == @alpha
  end
end

# ============================================================================
#  RPG::* - kanonische Datenklassen der RGSS1-Laufzeit (RPG Maker XP).
#  Jede Klasse trägt die XP-Standardwerte aus ihrem initialize; der Adapter
#  überschreibt nur die Felder, die die Rune3D-Datenbank tatsächlich liefert.
# ============================================================================
module RPG
  # Gemeinsame Zuweisung: setzt nur Felder, für die es einen Setter gibt.
  # Unbekannte Schlüssel werden ignoriert - das hält die Zuweisung verlustfrei
  # und tolerant gegenüber zusätzlichen Rune3D-Feldern.
  module Assignable
    def assign_attributes(attrs)
      attrs.each do |key, value|
        setter = "#{key}="
        public_send(setter, value) if respond_to?(setter)
      end
      self
    end
  end

  class AudioFile
    include Assignable
    attr_accessor :name, :volume, :pitch

    def initialize(name = '', volume = 100, pitch = 100)
      @name = name
      @volume = volume
      @pitch = pitch
    end
  end

  class MoveCommand
    include Assignable
    attr_accessor :code, :parameters

    def initialize(code = 0, parameters = [])
      @code = code
      @parameters = parameters
    end
  end

  class MoveRoute
    include Assignable
    attr_accessor :repeat, :skippable, :list

    def initialize
      @repeat = true
      @skippable = false
      @list = [RPG::MoveCommand.new]
    end
  end

  class EventCommand
    include Assignable
    attr_accessor :code, :indent, :parameters

    def initialize(code = 0, indent = 0, parameters = [])
      @code = code
      @indent = indent
      @parameters = parameters
    end
  end

  class Actor
    include Assignable
    attr_accessor :id, :name, :class_id, :initial_level, :final_level,
                  :exp_basis, :exp_inflation, :character_name, :character_hue,
                  :battler_name, :battler_hue, :parameters, :weapon_id,
                  :armor1_id, :armor2_id, :armor3_id, :armor4_id,
                  :weapon_set, :armor_set

    def initialize
      @id = 0
      @name = ''
      @class_id = 1
      @initial_level = 1
      @final_level = 99
      @exp_basis = 30
      @exp_inflation = 30
      @character_name = ''
      @character_hue = 0
      @battler_name = ''
      @battler_hue = 0
      @parameters = Table.new(6, 100)
      @parameters[0, 1] = 500
      @parameters[1, 1] = 500
      @parameters[2, 1] = 50
      @parameters[3, 1] = 50
      @parameters[4, 1] = 50
      @parameters[5, 1] = 50
      @weapon_id = 0
      @armor1_id = 0
      @armor2_id = 0
      @armor3_id = 0
      @armor4_id = 0
      @weapon_set = []
      @armor_set = []
    end
  end

  class Class
    include Assignable
    attr_accessor :id, :name, :position, :weapon_set, :armor_set,
                  :element_ranks, :state_ranks, :learnings,
                  :skill_name_valid, :skill_name

    def initialize
      @id = 0
      @name = ''
      @position = 0
      @weapon_set = []
      @armor_set = []
      @element_ranks = Table.new(1)
      @state_ranks = Table.new(1)
      @learnings = []
      @skill_name_valid = false
      @skill_name = ''
    end

    class Learning
      include Assignable
      attr_accessor :level, :skill_id

      def initialize
        @level = 1
        @skill_id = 1
      end
    end
  end

  class Item
    include Assignable
    attr_accessor :id, :name, :icon_name, :description, :scope, :occasion,
                  :animation1_id, :animation2_id, :menu_se, :common_event_id,
                  :price, :consumable, :parameter_type, :parameter_points,
                  :recover_hp_rate, :recover_hp, :recover_sp_rate, :recover_sp,
                  :hit, :pdef_f, :mdef_f, :variance, :element_set,
                  :plus_state_set, :minus_state_set

    def initialize
      @id = 0
      @name = ''
      @icon_name = ''
      @description = ''
      @scope = 0
      @occasion = 0
      @animation1_id = 0
      @animation2_id = 0
      @menu_se = RPG::AudioFile.new('', 80)
      @common_event_id = 0
      @price = 0
      @consumable = true
      @parameter_type = 0
      @parameter_points = 0
      @recover_hp_rate = 0
      @recover_hp = 0
      @recover_sp_rate = 0
      @recover_sp = 0
      @hit = 100
      @pdef_f = 0
      @mdef_f = 0
      @variance = 0
      @element_set = []
      @plus_state_set = []
      @minus_state_set = []
    end
  end

  class Skill
    include Assignable
    attr_accessor :id, :name, :icon_name, :description, :scope, :occasion,
                  :animation1_id, :animation2_id, :menu_se, :common_event_id,
                  :sp_cost, :power, :atk_f, :eva_f, :str_f, :dex_f, :agi_f,
                  :int_f, :hit, :pdef_f, :mdef_f, :variance, :element_set,
                  :plus_state_set, :minus_state_set

    def initialize
      @id = 0
      @name = ''
      @icon_name = ''
      @description = ''
      @scope = 0
      @occasion = 1
      @animation1_id = 0
      @animation2_id = 0
      @menu_se = RPG::AudioFile.new('', 80)
      @common_event_id = 0
      @sp_cost = 0
      @power = 0
      @atk_f = 0
      @eva_f = 0
      @str_f = 0
      @dex_f = 0
      @agi_f = 0
      @int_f = 100
      @hit = 100
      @pdef_f = 0
      @mdef_f = 100
      @variance = 15
      @element_set = []
      @plus_state_set = []
      @minus_state_set = []
    end
  end

  class Weapon
    include Assignable
    attr_accessor :id, :name, :icon_name, :description, :animation1_id,
                  :animation2_id, :price, :atk, :pdef, :mdef, :str_plus,
                  :dex_plus, :agi_plus, :int_plus, :element_set,
                  :plus_state_set, :minus_state_set

    def initialize
      @id = 0
      @name = ''
      @icon_name = ''
      @description = ''
      @animation1_id = 0
      @animation2_id = 0
      @price = 0
      @atk = 0
      @pdef = 0
      @mdef = 0
      @str_plus = 0
      @dex_plus = 0
      @agi_plus = 0
      @int_plus = 0
      @element_set = []
      @plus_state_set = []
      @minus_state_set = []
    end
  end

  class Armor
    include Assignable
    attr_accessor :id, :name, :icon_name, :description, :kind, :auto_state_id,
                  :price, :pdef, :mdef, :eva, :str_plus, :dex_plus, :agi_plus,
                  :int_plus, :guard_element_set, :guard_state_set

    def initialize
      @id = 0
      @name = ''
      @icon_name = ''
      @description = ''
      @kind = 0
      @auto_state_id = 0
      @price = 0
      @pdef = 0
      @mdef = 0
      @eva = 0
      @str_plus = 0
      @dex_plus = 0
      @agi_plus = 0
      @int_plus = 0
      @guard_element_set = []
      @guard_state_set = []
    end
  end

  class Enemy
    include Assignable
    attr_accessor :id, :name, :battler_name, :battler_hue, :maxhp, :maxsp,
                  :str, :dex, :agi, :int, :atk, :pdef, :mdef, :eva,
                  :animation1_id, :animation2_id, :element_ranks, :state_ranks,
                  :actions, :exp, :gold, :item_id, :weapon_id, :armor_id,
                  :treasure_prob

    def initialize
      @id = 0
      @name = ''
      @battler_name = ''
      @battler_hue = 0
      @maxhp = 500
      @maxsp = 500
      @str = 50
      @dex = 50
      @agi = 50
      @int = 50
      @atk = 100
      @pdef = 100
      @mdef = 100
      @eva = 0
      @animation1_id = 0
      @animation2_id = 0
      @element_ranks = Table.new(1)
      @state_ranks = Table.new(1)
      @actions = [RPG::Enemy::Action.new]
      @exp = 0
      @gold = 0
      @item_id = 0
      @weapon_id = 0
      @armor_id = 0
      @treasure_prob = 100
    end

    class Action
      include Assignable
      attr_accessor :kind, :basic, :skill_id, :condition_type,
                    :condition_param1, :condition_param2, :rating

      def initialize
        @kind = 0
        @basic = 0
        @skill_id = 1
        @condition_type = 0
        @condition_param1 = 0
        @condition_param2 = 0
        @rating = 5
      end
    end
  end

  class Troop
    include Assignable
    attr_accessor :id, :name, :members, :pages

    def initialize
      @id = 0
      @name = ''
      @members = []
      @pages = [RPG::Troop::Page.new]
    end

    class Member
      include Assignable
      attr_accessor :enemy_id, :x, :y, :hidden, :immortal

      def initialize
        @enemy_id = 1
        @x = 0
        @y = 0
        @hidden = false
        @immortal = false
      end
    end

    class Page
      include Assignable
      attr_accessor :condition, :span, :list

      def initialize
        @condition = RPG::Troop::Page::Condition.new
        @span = 0
        @list = [RPG::EventCommand.new]
      end

      class Condition
        include Assignable
        attr_accessor :turn_valid, :enemy_valid, :actor_valid, :switch_valid,
                      :turn_a, :turn_b, :enemy_index, :enemy_hp, :actor_id,
                      :actor_hp, :switch_id

        def initialize
          @turn_valid = false
          @enemy_valid = false
          @actor_valid = false
          @switch_valid = false
          @turn_a = 0
          @turn_b = 0
          @enemy_index = 0
          @enemy_hp = 50
          @actor_id = 1
          @actor_hp = 50
          @switch_id = 1
        end
      end
    end
  end

  class State
    include Assignable
    attr_accessor :id, :name, :animation_id, :restriction, :noncombat,
                  :zero_hp, :cant_get_exp, :cant_evade, :slip_damage, :rating,
                  :hit_rate, :maxhp_rate, :maxsp_rate, :str_rate, :dex_rate,
                  :agi_rate, :int_rate, :atk_rate, :pdef_rate, :mdef_rate,
                  :eva_rate, :battle_only, :hold_turn, :auto_release_prob,
                  :shock_release_prob, :guard_element_set, :plus_state_set,
                  :minus_state_set

    def initialize
      @id = 0
      @name = ''
      @animation_id = 0
      @restriction = 0
      @noncombat = false
      @zero_hp = false
      @cant_get_exp = false
      @cant_evade = false
      @slip_damage = false
      @rating = 5
      @hit_rate = 100
      @maxhp_rate = 100
      @maxsp_rate = 100
      @str_rate = 100
      @dex_rate = 100
      @agi_rate = 100
      @int_rate = 100
      @atk_rate = 100
      @pdef_rate = 100
      @mdef_rate = 100
      @eva_rate = 100
      @battle_only = true
      @hold_turn = 0
      @auto_release_prob = 0
      @shock_release_prob = 0
      @guard_element_set = []
      @plus_state_set = []
      @minus_state_set = []
    end
  end

  class Animation
    include Assignable
    attr_accessor :id, :name, :animation_name, :animation_hue, :position,
                  :frame_max, :frames, :timings

    def initialize
      @id = 0
      @name = ''
      @animation_name = ''
      @animation_hue = 0
      @position = 1
      @frame_max = 1
      @frames = [RPG::Animation::Frame.new]
      @timings = []
    end

    class Frame
      include Assignable
      attr_accessor :cell_max, :cell_data

      def initialize
        @cell_max = 0
        @cell_data = Table.new(0, 0)
      end
    end

    class Timing
      include Assignable
      attr_accessor :frame, :se, :flash_scope, :flash_color, :flash_duration,
                    :condition

      def initialize
        @frame = 0
        @se = RPG::AudioFile.new('', 80)
        @flash_scope = 0
        @flash_color = Color.new(255, 255, 255, 255)
        @flash_duration = 5
        @condition = 0
      end
    end
  end

  class Tileset
    include Assignable
    attr_accessor :id, :name, :tileset_name, :autotile_names, :panorama_name,
                  :panorama_hue, :fog_name, :fog_hue, :fog_opacity,
                  :fog_blend_type, :fog_zoom, :fog_sx, :fog_sy, :battleback_name,
                  :passages, :priorities, :terrain_tags

    def initialize
      @id = 0
      @name = ''
      @tileset_name = ''
      @autotile_names = ['', '', '', '', '', '', '']
      @panorama_name = ''
      @panorama_hue = 0
      @fog_name = ''
      @fog_hue = 0
      @fog_opacity = 64
      @fog_blend_type = 0
      @fog_zoom = 200
      @fog_sx = 0
      @fog_sy = 0
      @battleback_name = ''
      @passages = Table.new(384)
      @priorities = Table.new(384)
      @priorities[0] = 5
      @terrain_tags = Table.new(384)
    end
  end

  class CommonEvent
    include Assignable
    attr_accessor :id, :name, :trigger, :switch_id, :list

    def initialize
      @id = 0
      @name = ''
      @trigger = 0
      @switch_id = 1
      @list = [RPG::EventCommand.new]
    end
  end

  class Event
    include Assignable
    attr_accessor :id, :name, :x, :y, :pages

    def initialize(x = 0, y = 0)
      @id = 0
      @name = ''
      @x = x
      @y = y
      @pages = [RPG::Event::Page.new]
    end

    class Page
      include Assignable
      attr_accessor :condition, :graphic, :move_type, :move_speed,
                    :move_frequency, :move_route, :walk_anime, :step_anime,
                    :direction_fix, :through, :always_on_top, :trigger, :list

      def initialize
        @condition = RPG::Event::Page::Condition.new
        @graphic = RPG::Event::Page::Graphic.new
        @move_type = 0
        @move_speed = 3
        @move_frequency = 3
        @move_route = RPG::MoveRoute.new
        @walk_anime = true
        @step_anime = false
        @direction_fix = false
        @through = false
        @always_on_top = false
        @trigger = 0
        @list = [RPG::EventCommand.new]
      end

      class Condition
        include Assignable
        attr_accessor :switch1_valid, :switch2_valid, :variable_valid,
                      :self_switch_valid, :switch1_id, :switch2_id,
                      :variable_id, :variable_value, :self_switch_ch

        def initialize
          @switch1_valid = false
          @switch2_valid = false
          @variable_valid = false
          @self_switch_valid = false
          @switch1_id = 1
          @switch2_id = 1
          @variable_id = 1
          @variable_value = 0
          @self_switch_ch = 'A'
        end
      end

      class Graphic
        include Assignable
        attr_accessor :tile_id, :character_name, :character_hue, :direction,
                      :pattern, :opacity, :blend_type

        def initialize
          @tile_id = 0
          @character_name = ''
          @character_hue = 0
          @direction = 2
          @pattern = 0
          @opacity = 255
          @blend_type = 0
        end
      end
    end
  end

  class System
    include Assignable
    attr_accessor :magic_number, :party_members, :elements, :switches,
                  :variables, :windowskin_name, :title_name, :gameover_name,
                  :battle_transition, :title_bgm, :battle_bgm, :battle_end_me,
                  :gameover_me, :cursor_se, :decision_se, :cancel_se, :buzzer_se,
                  :equip_se, :shop_se, :save_se, :load_se, :battle_start_se,
                  :escape_se, :actor_collapse_se, :enemy_collapse_se, :words,
                  :test_battlers, :test_troop_id, :start_map_id, :start_x,
                  :start_y, :battleback_name, :battler_name, :battler_hue,
                  :edit_map_id

    def initialize
      @magic_number = 0
      @party_members = [1]
      @elements = [nil, '']
      @switches = [nil, '']
      @variables = [nil, '']
      @windowskin_name = ''
      @title_name = ''
      @gameover_name = ''
      @battle_transition = ''
      @title_bgm = RPG::AudioFile.new
      @battle_bgm = RPG::AudioFile.new
      @battle_end_me = RPG::AudioFile.new
      @gameover_me = RPG::AudioFile.new
      @cursor_se = RPG::AudioFile.new('', 80)
      @decision_se = RPG::AudioFile.new('', 80)
      @cancel_se = RPG::AudioFile.new('', 80)
      @buzzer_se = RPG::AudioFile.new('', 80)
      @equip_se = RPG::AudioFile.new('', 80)
      @shop_se = RPG::AudioFile.new('', 80)
      @save_se = RPG::AudioFile.new('', 80)
      @load_se = RPG::AudioFile.new('', 80)
      @battle_start_se = RPG::AudioFile.new('', 80)
      @escape_se = RPG::AudioFile.new('', 80)
      @actor_collapse_se = RPG::AudioFile.new('', 80)
      @enemy_collapse_se = RPG::AudioFile.new('', 80)
      @words = RPG::System::Words.new
      @test_battlers = []
      @test_troop_id = 1
      @start_map_id = 1
      @start_x = 0
      @start_y = 0
      @battleback_name = ''
      @battler_name = ''
      @battler_hue = 0
      @edit_map_id = 1
    end

    # XP-Wortschatz ($data_system.words). Die 20 XP-Felder stehen zuerst;
    # danach folgt die Rune3D-Erweiterung für die Beschriftungen, die XP in den
    # Defaultscripts fest verdrahtet hatte ("New Game", "Play Time", "Buy"...).
    # Sie sind jetzt genauso Daten: database.json -> system.words überschreibt
    # sie, und die Defaultscripts lesen sie über $data_system.words. Damit ist
    # die Oberfläche übersetzbar, ohne eine einzige Szene umzuschreiben -
    # und der Text steht weiter im Script-Editor (F11), nicht in main.rb.
    class Words
      include Assignable
      attr_accessor :gold, :hp, :sp, :str, :dex, :agi, :int, :atk, :pdef,
                    :mdef, :weapon, :armor1, :armor2, :armor3, :armor4,
                    :attack, :skill, :guard, :item, :equip
      # Rune3D-Erweiterung (kein RGSS1-Feld): Beschriftungen der XP-Fenster.
      attr_accessor :level, :exp, :next_exp, :equipment, :playtime, :steps,
                    :buy, :sell, :exit_shop, :possession, :fight, :escape,
                    :miss, :new_game, :continue_game, :shutdown, :save,
                    :status, :end_game, :cancel, :to_title

      def initialize
        @gold = 'G'
        @hp = 'HP'
        @sp = 'SP'
        @str = 'STR'
        @dex = 'DEX'
        @agi = 'AGI'
        @int = 'INT'
        @atk = 'ATK'
        @pdef = 'PDEF'
        @mdef = 'MDEF'
        @weapon = 'Waffe'
        @armor1 = 'Schild'
        @armor2 = 'Helm'
        @armor3 = 'Rüstung'
        @armor4 = 'Accessoire'
        @attack = 'Angriff'
        @skill = 'Fertigkeit'
        @guard = 'Verteidigung'
        @item = 'Item'
        @equip = 'Ausrüstung'
        # Rune3D-Erweiterung: deutsche Vorgaben statt der englischen Originale.
        @level = 'Lv'
        @exp = 'EXP'
        @next_exp = 'Nächste'
        @equipment = 'Ausrüstung'
        @playtime = 'Spielzeit'
        @steps = 'Schritte'
        @buy = 'Kaufen'
        @sell = 'Verkaufen'
        @exit_shop = 'Verlassen'
        @possession = 'Im Besitz'
        @fight = 'Kämpfen'
        @escape = 'Flucht'
        @miss = 'Daneben'
        @new_game = 'Neues Spiel'
        @continue_game = 'Fortsetzen'
        @shutdown = 'Beenden'
        @save = 'Speichern'
        @status = 'Status'
        @end_game = 'Spiel beenden'
        @cancel = 'Abbrechen'
        @to_title = 'Zum Titel'
      end
    end

    class TestBattler
      include Assignable
      attr_accessor :actor_id, :level, :weapon_id, :armor1_id, :armor2_id,
                    :armor3_id, :armor4_id

      def initialize
        @actor_id = 1
        @level = 1
        @weapon_id = 0
        @armor1_id = 0
        @armor2_id = 0
        @armor3_id = 0
        @armor4_id = 0
      end
    end
  end

  # RPG::Map (A8/B-1): das Karten-Objekt, das Game_Map#setup über load_data
  # liest. Rune3D-Karten sind JSON (3D-Terrain); der Adapter map_from_json
  # baut daraus dieses XP-Objekt. data ist die XP-Kacheltabelle (3 Ebenen),
  # events ein Hash {id => RPG::Event}. Die 3D-Welt bleibt die Quelle der
  # Wahrheit; diese Sicht bedient nur die RGSS-Skripte.
  class Map
    include Assignable
    attr_accessor :tileset_id, :width, :height, :autoplay_bgm, :autoplay_bgs,
                  :bgm, :bgs, :encounter_list, :encounter_step, :data, :events

    def initialize(width = 0, height = 0)
      @tileset_id = 1
      @width = width
      @height = height
      # A8/B-3: XP trennt Flag (autoplay_bgm, bool) und Klang (bgm, AudioFile).
      # Game_Map#autoplay prüft das Flag und spielt @map.bgm.
      @autoplay_bgm = false
      @autoplay_bgs = false
      @bgm = RPG::AudioFile.new
      @bgs = RPG::AudioFile.new('', 80)
      @encounter_list = []
      @encounter_step = 30
      @data = Table.new(width, height, 3)
      @events = {}
    end
  end

  # RPG::MapInfo: Eintrag der Kartenliste (Data/MapInfos.rxdata). Rune3D
  # führt Karten als JSON-Dateien; diese Sicht bedient RGSS-Skripte.
  class MapInfo
    include Assignable
    attr_accessor :name, :parent_id, :order, :expanded, :scroll_x, :scroll_y

    def initialize
      @name = ''
      @parent_id = 0
      @order = 0
      @expanded = false
      @scroll_x = 0
      @scroll_y = 0
    end
  end
end

# ============================================================================
#  Adapter: Rune3D-Datenbank (JSON, String-IDs) -> XP-$data_* (Integer-Index).
#
#  Die Rune3D-Datenbank bleibt die Quelle der Wahrheit und wird NICHT verändert
#  (verlustfrei). Der Adapter liest sie, vergibt 1-basierte Indizes in der
#  Reihenfolge der Einträge und übersetzt die Felder in die XP-Namen. Quer-
#  verweise (Skill-/State-/Gegner-/Klassen-Namen) werden über Index-Tabellen
#  aufgelöst. Fehlende XP-Felder behalten ihre kanonischen Standardwerte.
# ============================================================================
module RPG
  # Ergebnis von from_database: die $data_*-Arrays plus Index-Tabellen.
  # index[:skills]['kraftschlag'] #=> 1 ; data[:skills][1] #=> RPG::Skill.
  module Adapter
    module_function

    # Zielbereich (XP scope) aus dem Rune3D-Zielwort.
    SCOPE = { 'none' => 0, 'enemy' => 1, 'all_enemies' => 2, 'ally' => 3,
              'all_allies' => 4, 'ally_dead' => 5, 'all_allies_dead' => 6,
              'self' => 7, 'user' => 7 }.freeze

    # XP Armor#kind ist der Platz: 0 Schild, 1 Helm, 2 Körper, 3 Accessoire.
    # Rune3D pflegt ihn im Feld `slot`; `kind` ist dort die Sammlungsart.
    ARMOR_KIND = { 'shield' => 0, 'head' => 1, 'helmet' => 1,
                   'body' => 2, 'accessory' => 3 }.freeze

    def scope_of(value)
      return value if value.is_a?(Integer)

      SCOPE.fetch(value.to_s, 0)
    end

    # 1-basierter Index eines Eintrags in einer Sammlung (per String-ID oder
    # Name); nil, wenn es ihn nicht gibt. Index 0 bleibt wie in XP frei (nil).
    def index_of(collection, key)
      return nil if key.nil?

      ziel = key.to_s
      collection.each_with_index do |eintrag, i|
        next unless eintrag.is_a?(Hash)

        return i + 1 if eintrag['id'].to_s == ziel || eintrag['name'].to_s == ziel
      end
      nil
    end

    # XP-Sicht einer Sammlung: ein Array mit Index 0 = nil (wie XP), das
    # ZUSÄTZLICH eine Rune3D-String-ID annimmt. XP indiziert mit Integer
    # ($data_weapons[actor.weapon_id]), Rune3D nennt die Dinge beim Namen -
    # und ein Entwickler im Script-Editor schreibt natürlich
    # $data_items['heiltrank']. Beides trifft denselben Eintrag, es gibt keine
    # zweite Datenhaltung. Reine Zahlen-Strings fallen auf den Index zurück.
    class DataArray < Array
      attr_accessor :schluessel_tabelle

      def [](schluessel)
        if schluessel.is_a?(String) && !schluessel.empty?
          nr = schluessel_tabelle && schluessel_tabelle[schluessel]
          return super(nr) if nr
          return super(schluessel.to_i) if schluessel.match?(/\A\d+\z/)

          return nil
        end
        super
      end
    end

    # Eine Sammlung in ein XP-Array [nil, obj1, obj2, ...] überführen. Jeder
    # Eintrag wird über den Block in XP-Felder übersetzt; der Block liefert ein
    # Hash mit XP-Schlüsseln, das auf ein frisches Objekt angewandt wird.
    def array_aus(liste, klass)
      array = [nil]
      (liste || []).each_with_index do |hash, i|
        next unless hash.is_a?(Hash)

        objekt = klass.new
        objekt.id = i + 1
        felder = yield(hash, i + 1) || {}
        objekt.assign_attributes(felder)
        array << objekt
      end
      array
    end

    # Parameter-Tabelle (6 x 100) aus den Rune3D-Grundwerten erzeugen. Zeile 1
    # entspricht den Startwerten; höhere Stufen wachsen linear (Feinabgleich
    # der Kurven ist Sache der Kampf-Stufen A5/A6).
    def parameter_tabelle(basis)
      tabelle = Table.new(6, 100)
      wachstum = [basis[0] / 10, 1].max
      1.upto(99) do |level|
        faktor = level - 1
        tabelle[0, level] = basis[0] + wachstum * faktor
        tabelle[1, level] = basis[1] + [basis[1] / 12, 1].max * faktor
        tabelle[2, level] = basis[2] + [basis[2] / 12, 1].max * faktor
        tabelle[3, level] = basis[3] + [basis[3] / 12, 1].max * faktor
        tabelle[4, level] = basis[4] + [basis[4] / 12, 1].max * faktor
        tabelle[5, level] = basis[5] + [basis[5] / 12, 1].max * faktor
      end
      tabelle
    end

    # B5: F9 pflegt einen nackten Namen, XP einen AudioFile-Hash. Beides gilt.
    def audio(wert, standard_name = '')
      return RPG::AudioFile.new(wert.to_s.strip, 80) if wert.is_a?(String)
      return RPG::AudioFile.new(standard_name, 80) unless wert.is_a?(Hash)

      RPG::AudioFile.new(wert['name'].to_s, wert.fetch('volume', 80),
                         wert.fetch('pitch', 100))
    end

    # A8/B-1: Rune3D-Karten-JSON -> RPG::Map. Die 3D-Welt (Terrain, Objekte,
    # Events in Weltmetern) bleibt die Quelle der Wahrheit; diese XP-Sicht
    # bedient Game_Map#setup und die RGSS-Skripte. Kachel-data bleibt leer
    # (Rune3D rendert 3D-Terrain, keine 2D-Kacheln); Events werden auf XP-
    # Seiten abgebildet, Zufallskämpfe auf Truppen-Indizes.
    def map_from_json(map, db = {})
      map = {} unless map.is_a?(Hash)
      db = {} unless db.is_a?(Hash)
      terrain = map['terrain'].is_a?(Hash) ? map['terrain'] : {}
      breite = (terrain['width'] || terrain['size'] || 0).to_f.round
      hoehe = (terrain['height'] || terrain['size'] || 0).to_f.round
      breite = 1 if breite < 1
      hoehe = 1 if hoehe < 1

      karte = RPG::Map.new(breite, hoehe)
      karte.tileset_id = tileset_index(map, db)
      karte.encounter_step = encounter_step(map)
      karte.encounter_list = encounter_list(map, db)
      # A8/B-3: Klang (bgm/bgs) und Auto-Play-Flag trennen wie in XP. Spielt
      # automatisch, wenn die Karte einen Klang mit Namen vorgibt.
      karte.bgm = audio(map['bgm'])
      karte.bgs = audio(map['bgs'])
      karte.autoplay_bgm = !karte.bgm.name.to_s.empty?
      karte.autoplay_bgs = !karte.bgs.name.to_s.empty?
      karte.events = events_aus(map, db)
      karte
    end

    # Tileset-Index: Kartenfeld "tileset" (Name/ID) oder das erste Tileset.
    def tileset_index(map, db)
      liste = (db['tilesets'] || []).select { |t| t.is_a?(Hash) }
      schluessel = map['tileset'].to_s
      unless schluessel.empty?
        liste.each_with_index do |t, i|
          return i + 1 if t['id'].to_s == schluessel || t['name'].to_s == schluessel
        end
      end
      liste.empty? ? 1 : 1
    end

    def encounter_step(map)
      enc = map['encounters']
      return 30 unless enc.is_a?(Hash)

      n = enc['steps']
      return n if n.is_a?(Integer) && n.positive?
      return n.to_i if n.is_a?(Float) && n.finite? && n >= 1 && n == n.floor

      30
    end

    def encounter_list(map, db)
      enc = map['encounters']
      return [] unless enc.is_a?(Hash)

      troops = enc['troops']
      return [] unless troops.is_a?(Array)

      troops.filter_map do |t|
        next unless t.is_a?(String) && !t.strip.empty?

        index_of(db['troops'] || [], t)
      end
    end

    # Events-Array (Rune3D) -> Hash {id => RPG::Event}. Rune3D-Event-x/z sind
    # Weltmeter; XP-x/y übernimmt sie unverändert (die 3D-Brücke rechnet).
    def events_aus(map, _db)
      liste = map['events']
      return {} unless liste.is_a?(Array)

      hash = {}
      liste.each_with_index do |e, i|
        next unless e.is_a?(Hash)

        id = e['id'].is_a?(Integer) ? e['id'] : i + 1
        event = RPG::Event.new(e['x'].to_f, e['z'].to_f)
        event.id = id
        event.name = e['name'].to_s
        event.pages = seiten_aus(e['pages'])
        hash[id] = event
      end
      hash
    end

    def seiten_aus(pages)
      return [RPG::Event::Page.new] unless pages.is_a?(Array) && !pages.empty?

      pages.filter_map do |p|
        next unless p.is_a?(Hash)

        seite = RPG::Event::Page.new
        seite.trigger = p['trigger'].to_i if p.key?('trigger')
        seite.move_type = p['move_type'].to_i if p.key?('move_type')
        seite.move_speed = p['move_speed'].to_i if p.key?('move_speed')
        seite.move_frequency = p['move_frequency'].to_i if p.key?('move_frequency')
        seite.through = !!p['through'] if p.key?('through')
        seite.walk_anime = !!p['walk_anime'] if p.key?('walk_anime')
        seite.step_anime = !!p['step_anime'] if p.key?('step_anime')
        seite.direction_fix = !!p['direction_fix'] if p.key?('direction_fix')
        seite.always_on_top = !!p['always_on_top'] if p.key?('always_on_top')
        if p['graphic'].is_a?(Hash)
          g = p['graphic']
          seite.graphic.character_name = g['character_name'].to_s
          seite.graphic.character_hue = g['character_hue'].to_i
          seite.graphic.direction = g['direction'].to_i if g.key?('direction')
          seite.graphic.pattern = g['pattern'].to_i if g.key?('pattern')
          seite.graphic.opacity = g['opacity'].to_i if g.key?('opacity')
        end
        seite.list = befehlsliste(p['list'])
        seite
      end
    end

    # Rune3D-Befehlsliste (Hashes mit "cmd") -> RPG::EventCommand-Array.
    # Der XP-Interpreter liest code/parameters; die Brücke (B-2) übersetzt
    # die Rune3D-Befehle. Hier wird die Rohliste als Parameter abgelegt,
    # damit nichts verloren geht; ein abschließendes 0-Kommando fehlt nie.
    def befehlsliste(liste)
      return [RPG::EventCommand.new] unless liste.is_a?(Array)

      cmds = liste.filter_map do |c|
        next unless c.is_a?(Hash)

        cmd = RPG::EventCommand.new
        cmd.code = c['code'].to_i if c.key?('code')
        cmd.parameters = [c]
        cmd
      end
      cmds << RPG::EventCommand.new(0, 0, []) if cmds.empty? || cmds.last.code != 0
      cmds
    end

    # Haupteinstieg. db = Database.database (Rune3D), sys = Database.system.
    def from_database(db, sys)
      db = {} unless db.is_a?(Hash)
      sys = {} unless sys.is_a?(Hash)
      index = {}
      data = {}

      %w[actors items skills states weapons armors classes enemies troops
         animations tilesets common_events].each do |name|
        index[name.to_sym] = {}
        (db[name] || []).each_with_index do |h, i|
          next unless h.is_a?(Hash)

          index[name.to_sym][h['id'].to_s] = i + 1
          index[name.to_sym][h['name'].to_s] = i + 1 unless h['name'].to_s.empty?
        end
      end

      # Klassen: die Datenbank-Klassen plus eine Klasse je Helden-Klassenname,
      # der noch fehlt. XP ordnet jedem Helden eine Klasse mit Lernings zu; die
      # Rune3D-Helden nennen Klassen beim Namen ("Krieger"), die nicht zwingend
      # in der Klassenliste stehen. Fehlende Klassen werden nur in der XP-Sicht
      # ergänzt (die JSON-Quelle bleibt unverändert).
      klassen_liste = (db['classes'] || []).select { |c| c.is_a?(Hash) }.map(&:dup)
      bekannte = klassen_liste.map { |c| c['name'].to_s }
      (db['actors'] || []).each do |h|
        next unless h.is_a?(Hash)

        name = h['class'].to_s
        next if name.empty? || bekannte.include?(name)

        klassen_liste << { 'id' => name, 'name' => name }
        bekannte << name
      end
      index[:classes] = {}
      klassen_liste.each_with_index do |c, i|
        index[:classes][c['id'].to_s] = i + 1
        index[:classes][c['name'].to_s] = i + 1 unless c['name'].to_s.empty?
      end
      # weapon_set/armor_set werden weiter unten gefüllt - sie brauchen die
      # fertigen Waffen-/Rüstungslisten (Reihenfolge der Übersetzung).
      data[:classes] = array_aus(klassen_liste, RPG::Class) do |h, _id|
        { 'name' => h['name'].to_s }
      end

      data[:actors] = array_aus(db['actors'], RPG::Actor) do |h, _id|
        class_id = index_of(klassen_liste, h['class']) || 1
        { 'name' => h['name'].to_s, 'class_id' => class_id,
          'initial_level' => h.fetch('level', 1),
          'character_name' => h['id'].to_s, 'battler_name' => h['id'].to_s,
          'parameters' => parameter_tabelle(
            [h.fetch('hp', 500), h.fetch('mp', 500), h.fetch('atk', 50),
             h.fetch('def', 50), h.fetch('agi', 50), h.fetch('spi', 50)]
          ),
          'weapon_set' => [], 'armor_set' => [] }
      end
      # Lernings je Klasse aus den Fertigkeiten der zugehörigen Helden (XP
      # lernt Fertigkeiten über die Klasse). Mehrere Helden einer Klasse
      # vereinigen ihre Lernings.
      data[:actors].each_with_index do |actor, i|
        next if actor.nil?

        roh = db['actors'][i - 1]
        klasse = data[:classes][actor.class_id]
        next unless klasse

        (roh['skills'] || []).each do |s|
          sid = index_of(db['skills'], s)
          next unless sid
          next if klasse.learnings.any? { |l| l.skill_id == sid }

          klasse.learnings << RPG::Class::Learning.new.assign_attributes(
            'level' => 1, 'skill_id' => sid
          )
        end
      end

      data[:items] = array_aus(db['items'], RPG::Item) do |h, _id|
        kind = h['kind'].to_s
        power = h.fetch('power', 0)
        felder = { 'name' => h['name'].to_s, 'description' => h['desc'].to_s,
                   'price' => h.fetch('price', 0), 'occasion' => 0 }
        case kind
        when 'heal'
          felder.merge!('scope' => 3, 'recover_hp' => power, 'consumable' => true)
        when 'mana'
          felder.merge!('scope' => 3, 'recover_sp' => power, 'consumable' => true)
        when 'money'
          felder.merge!('scope' => 7, 'parameter_type' => 3,
                        'parameter_points' => power, 'consumable' => true)
        else
          felder.merge!('scope' => 0, 'consumable' => false)
        end
        felder
      end

      data[:skills] = array_aus(db['skills'], RPG::Skill) do |h, _id|
        plus = []
        sid = index_of(db['states'], h['state'])
        plus << sid if sid
        { 'name' => h['name'].to_s, 'description' => h['desc'].to_s,
          'scope' => scope_of(h['scope']), 'sp_cost' => h.fetch('mp', 0),
          'power' => h.fetch('power', 0), 'plus_state_set' => plus,
          'occasion' => h['kind'].to_s == 'damage' ? 1 : 0 }
      end

      data[:states] = array_aus(db['states'], RPG::State) do |h, _id|
        kind = h['kind'].to_s
        felder = { 'name' => h['name'].to_s, 'hold_turn' => h.fetch('turns', 0),
                   'restriction' => 0, 'rating' => 5 }
        case kind
        when 'poison'
          felder['slip_damage'] = true
        when 'def_up'
          felder['pdef_rate'] = 100 + h.fetch('power', 0) * 5
        when 'atk_up'
          felder['atk_rate'] = 100 + h.fetch('power', 0) * 5
        when 'regen'
          felder['slip_damage'] = false
        end
        felder
      end

      data[:weapons] = array_aus(db['weapons'], RPG::Weapon) do |h, _id|
        { 'name' => h['name'].to_s, 'description' => h['desc'].to_s,
          'atk' => h.fetch('atk', 0), 'price' => h.fetch('price', 0) }
      end

      # XP Armor#kind ist der Platz: 0 Schild, 1 Helm, 2 Körper, 3 Accessoire.
      # Rune3D pflegt ihn im Feld `slot` (shield/head/body/accessory); `kind`
      # ist dort die Sammlungsart ("armor") und darf nicht als Zahl durchgehen -
      # sonst findet Window_EquipItem nie eine passende Rüstung.
      data[:armors] = array_aus(db['armors'], RPG::Armor) do |h, _id|
        kind = h['kind']
        kind = ARMOR_KIND[h['slot'].to_s.strip.downcase] || 2 unless kind.is_a?(Integer)
        { 'name' => h['name'].to_s, 'description' => h['desc'].to_s,
          'pdef' => h.fetch('def', 0), 'mdef' => h.fetch('spi', 0),
          'price' => h.fetch('price', 0), 'kind' => kind,
          'icon_name' => h['icon'].to_s }
      end

      # XP: weapon_set/armor_set sind Integer-Indizes der erlaubten Ausrüstung.
      # Rune3D pflegt String-IDs in classes[].weapons/armors - und eine LEERE
      # Liste schränkt dort nicht ein (Party.equipment_allowed?). Damit das
      # XP-Fenster (Window_EquipItem prüft weapon_set.include?(i)) dieselbe
      # Freiheit sieht, bedeutet leer hier: alle Indizes. Eine gepflegte Liste
      # bleibt eine echte Einschränkung.
      alle_waffen = (1...data[:weapons].size).to_a
      alle_ruestungen = (1...data[:armors].size).to_a
      data[:classes].each_with_index do |klasse, i|
        next if klasse.nil?

        roh = klassen_liste[i - 1] || {}
        w = Array(roh['weapons']).filter_map { |e| index_of(db['weapons'], e) }
        a = Array(roh['armors']).filter_map { |e| index_of(db['armors'], e) }
        klasse.weapon_set = w.empty? ? alle_waffen.dup : w
        klasse.armor_set = a.empty? ? alle_ruestungen.dup : a
      end

      data[:enemies] = array_aus(db['enemies'], RPG::Enemy) do |h, _id|
        item_id = index_of(db['items'], h['drop']) || 0
        { 'name' => h['name'].to_s, 'battler_name' => h['id'].to_s,
          'maxhp' => h.fetch('hp', 500), 'maxsp' => h.fetch('mp', 500),
          'str' => h.fetch('atk', 50), 'dex' => h.fetch('def', 50),
          'agi' => h.fetch('agi', 50), 'int' => h.fetch('spi', 50),
          'atk' => h.fetch('atk', 100), 'pdef' => h.fetch('def', 100),
          'mdef' => h.fetch('spi', 100), 'exp' => h.fetch('exp', 0),
          'gold' => h.fetch('gold', 0), 'item_id' => item_id,
          'treasure_prob' => (h.fetch('drop_rate', 1.0) * 100).to_i }
      end

      data[:troops] = array_aus(db['troops'], RPG::Troop) do |h, _id|
        mitglieder = (h['enemies'] || []).each_with_index.map do |name, i|
          eid = index_of(db['enemies'], name)
          next nil unless eid

          RPG::Troop::Member.new.assign_attributes(
            'enemy_id' => eid, 'x' => 160 + i * 120, 'y' => 200,
            'hidden' => false, 'immortal' => false
          )
        end.compact
        { 'name' => h['name'].to_s, 'members' => mitglieder }
      end

      # B5: F9 nennt die Position beim Namen (top/middle/bottom/screen) und die
      # Bilderzahl `frames`; XP erwartet 0..3 und `frame_max`.
      animations_position = { 'top' => 0, 'middle' => 1, 'bottom' => 2, 'screen' => 3 }
      data[:animations] = array_aus(db['animations'], RPG::Animation) do |h, _id|
        pos = h['position']
        pos = animations_position.fetch(pos.to_s.strip.downcase, 1) if pos.is_a?(String)
        { 'name' => h['name'].to_s,
          'animation_name' => (h['animation_name'] || h['sheet']).to_s,
          'position' => pos.nil? ? 1 : pos.to_i,
          'frame_max' => h.fetch('frame_max', h.fetch('frames', 1)) }
      end

      data[:tilesets] = array_aus(db['tilesets'], RPG::Tileset) do |h, _id|
        { 'name' => h['name'].to_s, 'tileset_name' => h['tileset_name'].to_s,
          'panorama_name' => h['panorama_name'].to_s, 'fog_name' => h['fog_name'].to_s,
          'battleback_name' => h['battleback_name'].to_s }
      end

      # Gemeinsame Events: Trigger-Wort -> XP-Zahl (0 none, 1 auto, 2 parallel).
      trigger = { 'none' => 0, 'autorun' => 1, 'auto' => 1, 'parallel' => 2 }
      data[:common_events] = array_aus(db['common_events'], RPG::CommonEvent) do |h, _id|
        { 'name' => h['name'].to_s,
          'trigger' => trigger.fetch(h['trigger'].to_s, 0),
          'switch_id' => h.fetch('switch_id', 1),
          'list' => h['commands'] || h['list'] || [RPG::EventCommand.new] }
      end

      data[:system] = system_aus(db['system'] || {}, sys, index, db)

      # XP-Sicht indiziert mit Integer, Rune3D (und Projekt-Code im Script-
      # Editor) nennt die String-ID. DataArray kann beides - eine Tabelle, keine
      # zweite Datenhaltung. Die Klassen-Sicht bekommt zusätzlich die Namen der
      # nur aus Helden ergänzten Klassen, damit $data_classes[held.class_id]
      # (ein String wie "Krieger") trifft.
      data.each do |name, liste|
        next unless liste.is_a?(Array)

        tabelle = index[name] || {}
        sammlung = DataArray.new(liste)
        sammlung.schluessel_tabelle = tabelle
        data[name] = sammlung
      end
      { data: data, index: index }
    end

    # $data_system aus dem neuen database.json-Abschnitt "system" (XP-Werte)
    # und system.json (Rune3D-Start/Schalter/Variablen) zusammensetzen.
    def system_aus(xp, sys, _index, db = {})
      # B5: die Startparty nennt F9 beim Namen, XP als 1-basierte Nummer.
      namensliste = xp['party']
      mitglieder = []
      if namensliste.is_a?(Array) && !namensliste.empty?
        mitglieder = namensliste.filter_map { |name| index_of(Array(db['actors']), name) }.uniq
      end
      mitglieder = xp.fetch('party_members', [1]) if mitglieder.empty?
      system = RPG::System.new
      system.assign_attributes(
        'magic_number' => xp.fetch('magic_number', 0),
        'party_members' => mitglieder,
        'windowskin_name' => xp['windowskin_name'].to_s,
        'title_name' => xp['title_name'].to_s,
        'gameover_name' => xp['gameover_name'].to_s,
        'battle_transition' => xp['battle_transition'].to_s,
        'battleback_name' => xp['battleback_name'].to_s,
        'test_troop_id' => xp.fetch('test_troop_id', 1),
        'start_map_id' => xp.fetch('start_map_id', 1),
        'edit_map_id' => xp.fetch('edit_map_id', 1)
      )
      %w[title_bgm battle_bgm battle_end_me gameover_me cursor_se decision_se
         cancel_se buzzer_se equip_se shop_se save_se load_se battle_start_se
         escape_se actor_collapse_se enemy_collapse_se].each do |feld|
        system.public_send("#{feld}=", audio(xp[feld])) if xp.key?(feld)
      end
      system.words.assign_attributes(xp['words']) if xp['words'].is_a?(Hash)
      # Startposition aus system.json (Rune3D nennt x/z; XP start_x/start_y).
      start = sys['start'] || {}
      system.start_x = start['x'].to_i if start.key?('x')
      system.start_y = start['z'].to_i if start.key?('z')
      # Schalter/Variablen als id->Name-Array (Index 0 = nil wie in XP).
      system.switches = [nil] + (sys['switches'] || {}).keys
      system.variables = [nil] + (sys['variables'] || {}).keys
      system
    end
  end

  # Bequemer Einstieg für die RGSS-Schicht.
  def self.from_database(db, sys)
    Adapter.from_database(db, sys)
  end

  # A8/B-1: Rune3D-Karten-JSON -> RPG::Map (für Game_Map#setup / load_data).
  def self.map_from_json(map, db = {})
    Adapter.map_from_json(map, db)
  end
end
