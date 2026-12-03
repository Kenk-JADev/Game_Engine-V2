#encoding: utf-8
# ==============================================================================
#  Kopfloser Test: die 90 XP-Befehle an der ECHTEN Engine (Etappe 43).
#  Lädt GameState, Party, Battle, ScreenFx, Weather, Fade, Pictures, Mover,
#  MessageWindow, Shop, NameInput, RGSS und Interpreter mit Native-Attrappen
#  und lässt die Rpg-Programme darüber laufen. Kein GUI-/Sound-Hardwaretest.
#     ruby -I game/engine tools/event_commands_engine_test.rb
# ==============================================================================

module Rune
  ROOT = File.expand_path('..', __dir__)

  module Log
    @meldungen = []
    class << self
      attr_reader :meldungen
    end
    def self.info(_m) = nil
    def self.warn(m) = (@meldungen << [:warn, m])
    def self.error(m) = (@meldungen << [:error, m])
  end

  module Input
    @pressed = []
    class << self
      attr_accessor :pressed
    end
    def self.pressed?(key) = @pressed.include?(key)
    def self.down?(key) = @pressed.include?(key)
    def self.keys = @pressed
    def self.mouse_position = [0, 0]
    def self.mouse_pressed?(_button) = false
  end

  module Sound
    CALLS = []
    def self.play(name, volume = 1.0) = (CALLS << [:play, name, volume])
    def self.loop(name, volume = 1.0) = (CALLS << [:loop, name, volume])
    def self.stop(name) = (CALLS << [:stop, name])
    def self.stop_all = nil
  end

  module Player
    @pos = [0.0, 0.0, 0.0]
    class << self
      attr_accessor :pos
    end
    def self.teleport(x, y, z) = (self.pos = [x.to_f, y.to_f, z.to_f])
    def self.position = pos
    def self.on_ground? = true
    def self.yaw = 0.0
    def self.yaw=(wert); end
  end

  module Camera
    class << self
      attr_accessor :yaw, :shake
    end
    def self.shake=(wert); @shake = wert; end
    def self.scroll; @scroll ||= [0.0, 0.0]; end
    def self.scroll=(wert); @scroll = wert; end
  end

  module Window
    def self.width = 1280
    def self.height = 720
  end

  module Gfx
    CALLS = []
    def self.rect(*a) = (CALLS << [:rect, *a])
    def self.text(*a) = (CALLS << [:text, *a])
    def self.box(*a) = (CALLS << [:box, *a])
    def self.texture(*a) = nil
    def self.image(*a) = nil
    def self.fog(*a) = (CALLS << [:fog, *a])
    def self.picture(*a) = (CALLS << [:picture, *a])
    def self.clear_color(*a) = nil
  end

  module Simulation
    def self.paused=(wert); end
    def self.paused = false
  end

  module ImageLoader
    REGISTERED = []
    def self.size(_name) = [64, 64]
    def self.register(name, key) = (REGISTERED << [name, key])
  end
end

# Ein Event der Karte, wie Game.events ihn liefert.
class TestEvent
  attr_accessor :name, :x, :z, :id, :erased
  def initialize(name)
    @name = name
    @id = name
    @x = 0.0
    @z = 0.0
    @erased = false
  end
  def erase! = (@erased = true)
end

module Game
  @map = { 'name' => 'Testkarte', 'terrain' => { 'width' => 120.0, 'height' => 90.0 } }
  @events = [TestEvent.new('waechter')]
  @npcs = []
  class << self
    attr_accessor :map, :events, :npcs
  end
  def self.gy(_x, _z) = 0.0
  def self.map_id = 'dorf'
end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
require 'json'
require 'state'
require 'issues'
require 'data'
require 'party'
require 'battle'
require 'screen_fx'
require 'weather'
require 'fade'
require 'effects'
require 'image_loader'
require 'pictures'
require 'mover'
require 'message_window'
require 'map_effects'
require 'ui'
require 'shop'
require 'name_input'
require 'rgss'
require 'event_runtime'
require 'interpreter'
require 'rpg'

GameState.reset!({})
Party.setup(Database.database)
RGSS.setup
Rpg::EventCommands::EnginePorts.reset_warnungen!

KATALOG = Rpg.load_event_commands
BINDUNGEN = {
  'actors' => { 1 => 'arik' },
  'items' => { 3 => 'heiltrank' },
  'troops' => { 9 => 'waldweg' },
  'states' => { 11 => 'gift' },
  'skills' => { 50 => 'kraftschlag' },
  'maps' => { 7 => 'dorf' },
  'events' => { 7 => 'waechter' },
  'enemies' => { 8 => 'wolf' }
}.freeze

$pruefungen = 0
$fehler = 0

def check(name)
  $pruefungen += 1
  ok = yield
  if ok
    puts "  ok   #{name}" if ENV['VERBOSE']
  else
    $fehler += 1
    puts "  FAIL #{name}"
  end
rescue StandardError => e
  $pruefungen += 1
  $fehler += 1
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
end

def gleich(erwartet, tatsaechlich, name)
  check("#{name} (#{erwartet.inspect})") { erwartet == tatsaechlich }
end

def ports_fuer(interpreter: nil)
  Rpg::EventCommands::EnginePorts.build(katalog: KATALOG, bindungen: BINDUNGEN,
                                        interpreter: interpreter)
end

# Ein Frame wie in game/main.rb: die Engine-Module ticken mit, damit
# Bewegungsroute, Blende, Bilder und Timer wirklich fertig werden.
def frame(dt, interpreter = nil)
  interpreter&.update(dt)
  Mover.update(dt)
  Fade.update(dt)
  Pictures.update(dt)
  ScreenFx.update(dt)
  MapEffects.update(dt) if defined?(MapEffects)
  $game_system&.update(dt)
  AudioFiles.update(dt) if defined?(AudioFiles)
end

def laufen(programm_id, interpreter: nil, updates: 600, dt: 0.05)
  ports = ports_fuer(interpreter: interpreter)
  engine = Rpg.build_event_interpreter(catalog: KATALOG, ports: ports)
  engine.start(KATALOG.program(programm_id))
  updates.times do
    break unless engine.running?

    engine.update(dt)
    frame(dt, interpreter)
  end
  [engine, ports]
end

def befehl(typ, parameter, bloecke: {})
  definition = KATALOG.definition(typ)
  Rpg::EventCommands::Models::Command.new(
    commandType: typ, code: definition.code, indent: 0,
    params: Rpg::EventCommands::Typed.params_class(definition).from_params(parameter).to_h,
    children: bloecke
  )
end

# ticks: false lässt die Engine-Module stehen - so prüft man einen Effekt
# direkt nach dem Befehl, bevor Blende/Blitz/Wackeln wieder abgelaufen sind.
def einzeln(typ, parameter, interpreter: nil, bloecke: {}, updates: 30, ticks: true)
  programm = Rpg::EventCommands::Models::Program.new(id: 900, name: 'einzeln',
                                                     commands: [befehl(typ, parameter, bloecke: bloecke)])
  ports = ports_fuer(interpreter: interpreter)
  engine = Rpg.build_event_interpreter(catalog: KATALOG, ports: ports)
  engine.start(programm)
  updates.times do
    break unless engine.running?

    engine.update(0.05)
    frame(0.05, interpreter) if ticks
  end
  [engine, ports]
end

puts '== Tab 1: Zustand, Inventar, Party, System =='
GameState.reset!({})
Party.setup(Database.database)
RGSS.setup
Rune::Input.pressed = [:e]   # bestätigt Text, Wahl und Tasteneingabe
laufen(1)
Rune::Input.pressed = []

check('Schalter 101 steht in GameState') { GameState.switch('101') == true }
check('Variable 205 wurde gerechnet') { GameState.variable('205') != 0.0 }
check('Gold kam dazu') { Party.gold >= 25 }
gleich(4, Party.item_count('heiltrank'), 'zwei Heiltränke dazugekommen (Start 2)')
check('Held arik ist in der Party') { Party.member?('arik') }
check('Timer läuft') { $game_system.timer_seconds.positive? }
check('Windowskin gesetzt') { $game_system.windowskin_name == 'skin/obsidian' }
check('Kampf-BGM gesetzt') { $game_system.battle_bgm['name'].to_s != '' }
check('Kampf-End-ME gesetzt') { $game_system.battle_end_me['name'].to_s != '' }

einzeln('change_save_access', { 'allowed' => false })
check('Speichern gesperrt') { $game_system.save_disabled == true }
einzeln('change_menu_access', { 'allowed' => false })
check('Menü gesperrt') { $game_system.menu_disabled == true }
einzeln('change_encounter', { 'allowed' => false })
check('Begegnungen gesperrt') { $game_system.encounter_disabled == true }
einzeln('change_save_access', { 'allowed' => true })
check('Speichern wieder erlaubt') { $game_system.save_disabled == false }

einzeln('control_self_switch', { 'letter' => 'A', 'value' => true })
check('Self-Switch A gesetzt') { GameState.self_switch('program/900', 'A') == true }

einzeln('control_timer', { 'operation' => 'start', 'seconds' => 12.5 })
check('Timer auf 12,5 s') { (12.0..12.5).cover?($game_system.timer_seconds) }
einzeln('control_timer', { 'operation' => 'stop', 'seconds' => 0 })
check('Timer gestoppt') { $game_system.timer_working == false }

puts '== Tab 3: Heldenwerte =='
Party.setup(Database.database)
held = Party.held('arik')
start_hp = held.hp
einzeln('change_hp', { 'actor_id' => 1, 'operation' => 'subtract', 'amount' => 5, 'allow_knockout' => true })
gleich(start_hp - 5, Party.held('arik').hp, 'HP um 5 gesenkt')
einzeln('change_hp', { 'actor_id' => 1, 'operation' => 'add', 'amount' => 3, 'allow_knockout' => true })
gleich(start_hp - 2, Party.held('arik').hp, 'HP um 3 erhöht')

Party.held('arik').hp = 4
einzeln('change_hp', { 'actor_id' => 1, 'operation' => 'subtract', 'amount' => 99, 'allow_knockout' => false })
gleich(1, Party.held('arik').hp, 'ohne Knockout bleibt 1 HP')

start_mp = Party.held('arik').mp
einzeln('change_sp', { 'actor_id' => 1, 'operation' => 'subtract', 'amount' => 2 })
gleich(start_mp - 2, Party.held('arik').mp, 'SP/MP um 2 gesenkt')

einzeln('change_state', { 'actor_id' => 1, 'state_id' => 11, 'operation' => 'add' })
check('Zustand gift hinzugefügt') { Party.state_names(Party.held('arik')).include?('Gift') }
einzeln('change_state', { 'actor_id' => 1, 'state_id' => 11, 'operation' => 'remove' })
check('Zustand gift entfernt') { !Party.state_names(Party.held('arik')).include?('Gift') }

einzeln('change_skills', { 'actor_id' => 1, 'skill_id' => 50, 'operation' => 'add' })
check('Fertigkeit gelernt') { Party.skills('arik').include?('kraftschlag') }
einzeln('change_skills', { 'actor_id' => 1, 'skill_id' => 50, 'operation' => 'remove' })
check('Fertigkeit vergessen') { !Party.skills('arik').include?('kraftschlag') }

start_atk = Party.held('arik').atk
einzeln('change_parameters', { 'actor_id' => 1, 'parameter' => 'strength', 'operation' => 'add', 'amount' => 4 })
gleich(start_atk + 4, Party.held('arik').atk, 'XP strength wird zu atk')

einzeln('change_actor_name', { 'actor_id' => 1, 'name' => 'Arik der Alte' })
gleich('Arik der Alte', Party.held('arik').name, 'Held umbenannt')

Party.held('arik').hp = 1
einzeln('recover_all', { 'actor_id' => 1 })
check('vollständig geheilt') { Party.held('arik').hp == Party.held('arik').max_hp }

exp_vorher = Party.held('arik').exp
einzeln('change_exp', { 'actor_id' => 1, 'operation' => 'add', 'amount' => 40 })
check('Erfahrung gestiegen') { Party.held('arik').exp > exp_vorher }

puts '== Tab 2: Karte, Bilder, Screen, Audio, Wetter =='
RGSS.setup
Game.events = [TestEvent.new('waechter')]
laufen(2)

check('Kartenwechsel angefordert') { $game_temp.player_transferring == true }
gleich('dorf', $game_temp.player_new_map_id, 'Zielkarte über Bindung aufgelöst')
gleich(14, $game_temp.player_new_x, 'X = 14')
gleich(22, $game_temp.player_new_y, 'Y = 22')
gleich(8, $game_temp.player_new_direction, 'Blickrichtung up = 8')
check('Event versetzt') { Game.events.first.x == 4.0 && Game.events.first.z == 9.0 }
check('Bewegungsroute ist durchgelaufen') { !Mover.active? }
check('Spieler wurde versetzt') { Rune::Player.pos != [0.0, 0.0, 0.0] }

einzeln('play_bgm', { 'bgm_key' => 'bgm_ancient_citadel', 'volume' => 80, 'pitch' => 100 })
gleich('bgm_ancient_citadel', $game_system.playing_bgm['name'], 'BGM läuft')
gleich(80, $game_system.playing_bgm['volume'], 'BGM-Lautstärke 80')
einzeln('play_bgs', { 'bgs_key' => 'bgs_rain_on_stone', 'volume' => 60, 'pitch' => 100 })
gleich('bgs_rain_on_stone', $game_system.playing_bgs['name'], 'BGS läuft')
einzeln('show_picture', { 'picture_slot_id' => 20, 'picture_key' => 'pic_crest_seal',
                          'x' => 100, 'y' => 80, 'scale_x' => 100, 'scale_y' => 100,
                          'opacity' => 255, 'blend' => 'normal' })
check('Bild 20 sichtbar') { !Pictures.get(20).nil? }
gleich(100.0, Pictures.get(20)[:x], 'Bild bei x=100')
einzeln('change_screen_tone', { 'color' => { 'red' => 15, 'green' => -5, 'blue' => 25, 'gray' => 0 } })
gleich(15, ScreenFx.tone_aktuell[:r], 'Bildschirmton rot 15')
einzeln('set_weather_effects', { 'kind' => 'rain', 'intensity' => 6 })
gleich('regen', Weather.type, 'XP rain wird zu regen')
gleich(6.0, Weather.intensity, 'Intensität 6')

einzeln('set_move_route', { 'target' => 'player', 'wait' => false, 'repeat' => false,
                            'steps' => [{ 'action' => 'walk', 'direction' => 'up' },
                                        { 'action' => 'jump', 'dx' => 1, 'dz' => 0 },
                                        { 'action' => 'wait' }] })
route = Mover.routes.last
check('Route hat drei Schritte') { route && route.schritte.size == 3 }
check('Sprungschritt übersetzt') { route && route.schritte.include?('jump:1:0') }
check('Gehschritt übersetzt') { route && route.schritte.include?('move_up') }

einzeln('screen_flash', { 'color' => { 'red' => 255, 'green' => 74, 'blue' => 74 }, 'duration' => 0.5 }, ticks: false)
check('Blitz aktiv') { !ScreenFx.flash_aktuell.nil? }
check('Blitzfarbe rot erkannt') { ScreenFx.flash_aktuell[:farbe] == 'rot' }
# A9-Nachzug: ein RGB-Wert ausserhalb der fünf Namen bleibt jetzt EXAKT
# (ScreenFx.flash kann seit A4 echte RGB), statt auf einen Namen gerafft.
einzeln('screen_flash', { 'color' => { 'red' => 1, 'green' => 2, 'blue' => 3 }, 'duration' => 0.1 }, ticks: false)
check('A9: RGB-Blitz bleibt exakt (kein Namen-Raten mehr)') { ScreenFx.flash_aktuell[:hex] == 0x010203 }
check('A9: exakter RGB-Blitz meldet keine Grenze') { !Rpg::EventCommands::EnginePorts.fehlt?('screen_flash') }

einzeln('screen_shake', { 'strength' => 6, 'speed' => 4, 'duration' => 0.5 }, ticks: false)
check('Wackeln aktiv') { !ScreenFx.shake_aktuell.nil? }

einzeln('set_weather_effects', { 'kind' => 'snow', 'intensity' => 5 })
gleich('schnee', Weather.type, 'XP snow wird zu schnee')
gleich(5.0, Weather.intensity, 'Intensität 1:1 übernommen')

einzeln('change_transparent_flag', { 'transparent' => true })
check('Spieler transparent') { $game_player.transparent == true }

Fade.reset!   # Programm 2 hat bereits ausgeblendet; Blende neu starten
einzeln('execute_transition', { 'transition_key' => 'transition/rune_fade' }, ticks: false)
check('Übergang läuft') { Fade.laeuft? }
check('Übergang blendet aus') { Fade.alpha < 0.5 }

einzeln('memorize_bgm_bgs', {})
einzeln('play_bgm', { 'bgm_key' => 'bgm_ancient_citadel', 'volume' => 60, 'pitch' => 110 })
einzeln('restore_bgm_bgs', {})
check('BGM wiederhergestellt') { $game_system.playing_bgm['name'] == 'bgm_ancient_citadel' }

puts '== Tab 3: Kampf und Gegner =='
Party.setup(Database.database)
Battle.start('waldweg')
check('Kampf läuft') { Battle.active? }
gegner = Battle.enemies.first
start_hp = gegner.hp
einzeln('change_enemy_hp', { 'slot' => 0, 'operation' => 'subtract', 'amount' => 3, 'allow_knockout' => true })
gleich(start_hp - 3, Battle.enemies.first.hp, 'Gegner-HP gesenkt')
einzeln('deal_damage', { 'slot' => 0, 'amount' => 2, 'element_id' => 2 })
gleich(start_hp - 5, Battle.enemies.first.hp, 'Deal Damage wirkt')
einzeln('change_enemy_state', { 'slot' => 0, 'state_id' => 11, 'operation' => 'add' })
check('Gegner hat Zustand') { Battle.enemies.first.state?('gift') }
einzeln('change_enemy_state', { 'slot' => 0, 'state_id' => 11, 'operation' => 'remove' })
check('Gegnerzustand entfernt') { !Battle.enemies.first.state?('gift') }
einzeln('enemy_recover_all', { 'slot' => 0 })
check('Gegner geheilt') { Battle.enemies.first.hp == Battle.enemies.first.max_hp }
einzeln('abort_battle', {})
check('Kampf abgebrochen') { !Battle.active? }

puts '== UI: Text, Wahl, Zahl, Laden, Name, Screens =='
event_interpreter = Interpreter.new
einzeln('show_text', { 'lines' => ['Der Wächter hebt den Blick.'] }, interpreter: event_interpreter)
check('Textfenster offen') { event_interpreter.text_waiting? }
check('Zeilen sichtbar') { event_interpreter.visible_lines == ['Der Wächter hebt den Blick.'] }
Rune::Input.pressed = [:e]
event_interpreter.update(0.016)
Rune::Input.pressed = []
check('Text bestätigt') { !event_interpreter.text_waiting? }

event_interpreter = Interpreter.new
_engine, ports = einzeln('show_choices', { 'choices' => ['Ja', 'Nein'], 'cancel_index' => 1 },
                         interpreter: event_interpreter)
check('Wahl offen') { event_interpreter.busy_choices? }
Rune::Input.pressed = [:down]
event_interpreter.update(0.016)
Rune::Input.pressed = [:e]
event_interpreter.update(0.016)
Rune::Input.pressed = []
gleich(1, event_interpreter.choice_index, 'zweite Option gewählt')
check('Wahl geschlossen') { !event_interpreter.busy_choices? }

event_interpreter = Interpreter.new
einzeln('input_number', { 'variable_id' => 205, 'digits' => 3 }, interpreter: event_interpreter)
check('Zahleneingabe offen') { event_interpreter.busy_number? }
gleich(3, event_interpreter.num_input[:digits], 'drei Stellen')

einzeln('shop_processing', { 'shop_key' => 'shop/rune_market',
                             'goods' => [{ 'kind' => 'item', 'id' => 3, 'price' => 20, 'quantity' => 5 }] })
check('Laden offen') { Shop.active? }
Shop.close
einzeln('name_input_processing', { 'actor_id' => 1, 'max_length' => 8 })
check('Namenseingabe offen') { NameInput.active? }
NameInput.close

einzeln('call_menu_screen', {})
check('Menü angefordert') { $game_temp.menu_calling == true }
einzeln('call_save_screen', {})
check('Speichern angefordert') { $game_temp.save_calling == true }
einzeln('game_over', {})
check('Game Over angefordert') { $game_temp.gameover == true }
einzeln('return_to_title_screen', {})
check('Titel angefordert') { $game_temp.to_title == true }

einzeln('change_text_options', { 'background' => 'dim', 'position' => 'top', 'speed' => 4 })
gleich('oben', MessageWindow.position, 'Textposition oben')

puts '== Blockierende Fenster: Wahl, Zahl, Taste, Laden, Name =='
GameState.reset!({})
Party.setup(Database.database)
RGSS.setup

def programm_aus(id, commands)
  Rpg::EventCommands::Models::Program.new(id: id, name: "test#{id}", commands: commands)
end

def motor(interpreter: nil)
  ports = ports_fuer(interpreter: interpreter)
  [Rpg.build_event_interpreter(catalog: KATALOG, ports: ports), ports]
end

# Wahl: der gewählte Zweig muss wirklich laufen (XP 102).
wahl = befehl('show_choices', { 'choices' => ['Tor auf', 'Tor zu'], 'cancel_index' => 1 },
              bloecke: {
                'choice_0' => [befehl('control_switches', { 'from_id' => 301, 'to_id' => 301, 'value' => true })],
                'choice_1' => [befehl('control_switches', { 'from_id' => 302, 'to_id' => 302, 'value' => true })]
              })
interp = Interpreter.new
engine, = motor(interpreter: interp)
engine.start(programm_aus(901, [wahl]))
engine.update(0.05)
interp.update(0.05)
check('Wahl blockiert den Rpg-Interpreter') { engine.waiting? && engine.wait_kind == :ui }
check('Wahlfenster offen') { interp.busy_choices? }
Rune::Input.pressed = [:e]
interp.update(0.05)
Rune::Input.pressed = []
engine.update(0.05)
check('erster Wahlzweig lief') { GameState.switch('301') && !GameState.switch('302') }
check('Wahlprogramm zu Ende') { !engine.running? }
gleich(0, engine.choice_result, 'choice_result steht auf 0')

# Zahleneingabe: UI.nummer_eingabe schreibt, der Befehl liest danach (XP 103).
interp = Interpreter.new
engine, = motor(interpreter: interp)
engine.start(programm_aus(902, [befehl('input_number', { 'variable_id' => 205, 'digits' => 3 })]))
engine.update(0.05)
check('Zahleneingabe blockiert') { engine.wait_kind == :ui && interp.busy_number? }
feld = interp.num_input
Rune::Input.pressed = [:'7']
UI.nummer_eingabe(feld)
Rune::Input.pressed = [:e]
UI.nummer_eingabe(feld)
Rune::Input.pressed = []
interp.instance_variable_set(:@num_input, nil)
engine.update(0.05)
gleich(700, GameState.variable('205').to_i, 'Zahl 700 in Variable 205')
check('Zahlenprogramm zu Ende') { !engine.running? }

# Tasteneingabe wartet auf eine Taste (XP 105).
engine, = motor
engine.start(programm_aus(903, [befehl('button_input_processing', { 'variable_id' => 203 })]))
engine.update(0.05)
check('Tasteneingabe wartet') { engine.wait_kind == :ui }
check('noch kein Tastenwert') { GameState.variable('203').to_i.zero? }
Rune::Input.pressed = [:e]
engine.update(0.05)
Rune::Input.pressed = []
gleich(11, GameState.variable('203').to_i, 'Taste E wird zu 11')
check('Tastenprogramm zu Ende') { !engine.running? }

# Laden blockiert, bis das Fenster schließt (XP 302).
engine, = motor
engine.start(programm_aus(904, [befehl('shop_processing',
                                       { 'shop_key' => 'shop/rune_market',
                                         'goods' => [{ 'kind' => 'item', 'id' => 3, 'price' => 20 }] })]))
engine.update(0.05)
check('Laden blockiert') { Shop.active? && engine.wait_kind == :ui }
Shop.close
engine.update(0.05)
check('Laden zu, Programm läuft weiter') { !engine.running? }

# Namenseingabe: der neue Name wird nach dem Bestätigen gelesen (XP 303).
interp = Interpreter.new
engine, ports = motor(interpreter: interp)
gelesen = []
ports.dispatcher.subscribe('name.changed') { |nutzen| gelesen << nutzen[:name] }
engine.start(programm_aus(905, [befehl('name_input_processing', { 'actor_id' => 1, 'max_length' => 8 })]))
engine.update(0.05)
check('Namenseingabe blockiert') { NameInput.active? && engine.wait_kind == :ui }
NameInput.bestaetigen
engine.update(0.05)
check('Namenseingabe zu, Programm weiter') { !engine.running? }
gleich([Party.held('arik').name], gelesen, 'name.changed meldet den bestätigten Namen')

puts '== Etappe 48: die 30 neuen XP-Befehle wirken an der Engine =='
Rpg::EventCommands::EnginePorts.reset_warnungen!
Party.setup(Database.database)
MapEffects.reset!
Effects::PARTS.clear

# --- Tab 1/3: Waffen/Rüstungen-Bestand, Ausrüstung, Klasse, Grafik (127/128/319/321/322)
einzeln('change_weapons', { 'weapon_id' => 4, 'operation' => 'add', 'amount' => 2, 'include_equipment' => false })
gleich(2, Party.equipment_count('weapons', 'rune_blade'), 'Waffenbestand +2 (XP 127)')
einzeln('change_armors', { 'armor_id' => 5, 'operation' => 'add', 'amount' => 1, 'include_equipment' => false })
gleich(1, Party.equipment_count('armors', 'warded_cloak'), 'Rüstungsbestand +1 (XP 128)')
einzeln('change_weapons', { 'weapon_id' => 4, 'operation' => 'subtract', 'amount' => 1, 'include_equipment' => false })
gleich(1, Party.equipment_count('weapons', 'rune_blade'), 'Waffenbestand -1')
einzeln('change_equipment', { 'actor_id' => 1, 'slot' => 'weapon', 'item_id' => 4 })
gleich('rune_blade', Party.held('arik').equipment['weapon'], 'Ausrüstungsslot belegt (XP 319)')
einzeln('change_equipment', { 'actor_id' => 1, 'slot' => 'weapon', 'item_id' => 0 })
check('Ausrüstungsslot ausgezogen') { Party.held('arik').equipment['weapon'].nil? }
einzeln('change_actor_class', { 'actor_id' => 1, 'class_id' => 10 })
gleich('vanguard', Party.held('arik').class_id, 'Klasse gewechselt (XP 321)')
einzeln('change_actor_graphic', { 'actor_id' => 1, 'character_key' => 'char/kael',
                                  'face_key' => 'face/kael', 'battler_key' => 'battler/kael' })
gleich('char/kael', Party.held('arik').character_key, 'Charaktergrafik gesetzt (XP 322)')
gleich('face/kael', Party.held('arik').face_key, 'Facegrafik gesetzt')
check('Ausrüstung/Klasse/Grafik melden keine Grenze') do
  %w[change_weapons change_armors change_equipment change_actor_class change_actor_graphic]
    .none? { |typ| Rpg::EventCommands::EnginePorts.fehlt?(typ) }
end

# --- Tab 2: Karte Scroll/Nebel/Animation/Transparenz/Übergang (203-208/221)
einzeln('scroll_map', { 'direction' => 'right', 'distance' => 3, 'speed' => 4 })
40.times { MapEffects.update(0.05) }   # Scroll läuft zeitbasiert fertig (XP 203)
check('Kamera frei gescrollt (XP 203)') { (Rune::Camera.scroll[0] - 3.0).abs < 0.01 }
check('Scroll abgeschlossen') { !MapEffects.scrolling? }
einzeln('change_map_settings', { 'target' => 'battleback', 'asset_key' => 'bb/forest' })
gleich('bb/forest', MapEffects.battleback_key, 'Kampf-Hintergrund gesetzt (XP 204)')
einzeln('change_fog_color_tone', { 'color' => { 'r' => 10, 'g' => 20, 'b' => 30, 'gray' => 0 } })
gleich(10, MapEffects.fog[:tone][:r], 'Nebelfarbton gesetzt (XP 205)')
einzeln('change_fog_opacity', { 'opacity' => 120 })
gleich(120, MapEffects.fog[:opacity], 'Nebeldeckkraft gesetzt (XP 206)')
einzeln('show_animation', { 'target' => 'player', 'animation_key' => 'fx/rune_burst' })
check('Animation erzeugt Partikel (XP 207)') { Effects::PARTS.size >= 20 }
# B5: nennt der Befehl eine gepflegte Animation, steuert sie den Effekt.
Effects::PARTS.clear
einzeln('show_animation', { 'target' => 'player', 'animation_key' => 'Feuer' })
check('F9-Animation steuert Menge und Dauer (XP 207)') do
  eintrag = Database.database['animations'].find { |a| a['name'] == 'Feuer' }
  Effects::PARTS.size == eintrag['frames'] * 4 &&
    Effects::PARTS.all? { |p| (p[:max] - eintrag['duration'] / 40.0).abs < 1e-9 }
end
einzeln('change_transparent_flag', { 'transparent' => true })
check('Spieler transparent (XP 208)') { $game_player.transparent == true }
einzeln('prepare_transition', { 'transition_key' => 'transition/rune_fade' })
gleich('transition/rune_fade', MapEffects.transition_key, 'Übergang vorbereitet (XP 221)')
einzeln('change_windowskin', { 'skin_key' => 'skin/obsidian' })
gleich('skin/obsidian', MapEffects.windowskin_key, 'Windowskin geführt (XP 131)')
gleich('skin/obsidian', $game_system.windowskin_name, 'Windowskin in $game_system')
check('Karten-/Screen-Effekte melden keine Grenze') do
  %w[scroll_map change_map_settings change_fog_color_tone change_fog_opacity show_animation
     change_transparent_flag prepare_transition change_windowskin]
    .none? { |typ| Rpg::EventCommands::EnginePorts.fehlt?(typ) }
end

# --- Tab 3: Gegnerbefehle im laufenden Kampf (335/336/337/339)
Battle.start('waldweg')
check('Kampf für Gegnerbefehle läuft') { Battle.active? }
einzeln('enemy_transform', { 'slot' => 0, 'enemy_id' => 8 })
gleich('wolf', Battle.enemies[0].id, 'Gegner verwandelt (XP 336)')
einzeln('enemy_appearance', { 'slot' => 1 })
check('Gegner versteckt (XP 335 toggelt)') { !Battle.enemies[1].visible? }
einzeln('enemy_appearance', { 'slot' => 1 })
check('Gegner wieder sichtbar') { Battle.enemies[1].visible? }
Effects::PARTS.clear
einzeln('show_battle_animation', { 'slot' => 0, 'animation_key' => 'fx/rune_burst' })
check('Kampfanimation erzeugt Partikel (XP 337)') { Effects::PARTS.size >= 16 }
einzeln('force_action', { 'slot' => 0, 'action_key' => 'skill/rune_burst', 'target_slot' => 0 })
gleich(1, Battle.forced_actions.size, 'Erzwungene Aktion vorgemerkt (XP 339)')
check('Gegnerbefehle melden keine Grenze') do
  %w[enemy_transform enemy_appearance show_battle_animation force_action]
    .none? { |typ| Rpg::EventCommands::EnginePorts.fehlt?(typ) }
end
einzeln('abort_battle', {})
check('Kampf abgebrochen (XP 340)') { !Battle.active? }

puts '== Ehrliche Grenzen: was die Engine nicht kann, wird weiter gemeldet =='
Rpg::EventCommands::EnginePorts.reset_warnungen!
# Ein Ziel-Event, das es nicht gibt, kann die Engine nicht positionieren ->
# gemeldete Grenze (der RGB-Blitz ist seit A9 exakt und keine Grenze mehr).
einzeln('set_event_location', { 'target' => 'event', 'event_id' => 999_999,
                                'x' => 1, 'y' => 2 }, ticks: false)
check('unbekanntes Ziel-Event wird als Grenze gemeldet') { Rpg::EventCommands::EnginePorts.fehlt?('set_event_location') }
check('Warnungen stehen im Engine-Log') do
  Rune::Log.meldungen.any? { |stufe, text| stufe == :warn && text.include?('Rpg-Event:') }
end
check('keine stille Ausnahme') { Rpg::EventCommands::EnginePorts.warnungen.all? { |w| w[:grund].size > 5 } }

puts '== Dependency Injection: Attrappen statt Engine =='
attrappe = Class.new do
  attr_reader :werte
  def initialize = @werte = {}
  def switch(name) = @werte[name.to_s] || false
  def set_switch(name, value) = (@werte[name.to_s] = !!value)
end.new
ports = Rpg::EventCommands::EnginePorts.build(katalog: KATALOG, zustand: attrappe)
ports.switches.set(999, true)
check('injizierter Zustand bekommt den Schalter') { attrappe.werte['999'] == true }
check('echtes GameState bleibt unberührt') { GameState.switch('999') == false }

schrift = Class.new do
  attr_reader :aufrufe
  def initialize = @aufrufe = []
  def eval_code(code, _kontext) = (@aufrufe << code; true)
end.new
ports = Rpg::EventCommands::EnginePorts.build(katalog: KATALOG, scripts: schrift)
ports.script.run(script_key: 'script/check_gate', code: 'gate.check', context: {})
gleich(['gate.check'], schrift.aufrufe, 'Script-Hook läuft über die injizierte Schnittstelle')

puts '== A7: Event positionieren (XP 202) =='
wache = Game.events.first
interp = Interpreter.new
interp.start([{ 'cmd' => 'set_event_location', 'target' => 'event', 'event_id' => 'waechter',
                'x' => 6, 'y' => 8, 'direction' => 6 }])
12.times { interp.update(0.05) }
check('XP 202 versetzt ein benanntes Event') { wache.x == 6.0 && wache.z == 8.0 }
check('XP 202 ohne Ziel versetzt den Spieler') do
  Rune::Player.pos = [0.0, 0.0, 0.0]
  i = Interpreter.new
  i.start([{ 'cmd' => 'set_event_location', 'x' => 3, 'y' => 4 }])
  12.times { i.update(0.05) }
  Rune::Player.position[0] == 3.0 && Rune::Player.position[2] == 4.0
end
check('XP 202 mit this_event versetzt den Besitzer') do
  besitzer = Struct.new(:name, :x, :z, :id).new('bote', 0.0, 0.0, 'bote')
  i = Interpreter.new
  i.start([{ 'cmd' => 'set_event_location', 'target' => 'this_event', 'x' => 2, 'y' => 5 }], besitzer)
  12.times { i.update(0.05) }
  besitzer.x == 2.0 && besitzer.z == 5.0
end
check('XP 202 relativ versetzt um die Angabe') do
  i = Interpreter.new
  i.start([{ 'cmd' => 'set_event_location', 'target' => 'event', 'event_id' => 'waechter',
             'x' => 1, 'y' => -2, 'relative' => true }])
  12.times { i.update(0.05) }
  wache.x == 7.0 && wache.z == 6.0
end
check('move_player mit target versteht den Editor-202-Befehl') do
  i = Interpreter.new
  i.start([{ 'cmd' => 'move_player', 'target' => 'event', 'event_id' => 'waechter', 'x' => 9, 'y' => 9 }])
  12.times { i.update(0.05) }
  wache.x == 9.0 && wache.z == 9.0
end
check('unbekannte Figur warnt statt zu stürzen') do
  vorher = Rune::Log.meldungen.size
  i = Interpreter.new
  i.start([{ 'cmd' => 'set_event_location', 'target' => 'event', 'event_id' => 'niemand', 'x' => 1, 'y' => 1 }])
  12.times { i.update(0.05) }
  Rune::Log.meldungen.size > vorher && wache.x == 9.0
end

puts '== A7: Character-Bedingung (XP 111, 13. Art) =='
check('Position einer Figur vergleichen') do
  EventRuntime.condition_met?({ 'kind' => 'character', 'character' => 'waechter',
                                'param' => 'x', 'comparator' => '==', 'value' => 9 }, interp)
end
check('Gegenprobe ist falsch') do
  !EventRuntime.condition_met?({ 'kind' => 'character', 'character' => 'waechter',
                                 'param' => 'x', 'comparator' => '==', 'value' => 5 }, interp)
end
check('unbekannte Figur ist keine erfüllte Bedingung') do
  !EventRuntime.condition_met?({ 'kind' => 'character', 'character' => 'niemand',
                                 'param' => 'x', 'value' => 9 }, interp)
end
check('Verzweigung nimmt den Dann-Zweig der Character-Bedingung') do
  GameState.set_switch('401', false)
  i = Interpreter.new
  i.start([{ 'cmd' => 'conditional_branch', 'kind' => 'character', 'character' => 'waechter',
             'param' => 'x', 'comparator' => '==', 'value' => 9,
             'then' => [{ 'cmd' => 'switch', 'name' => '401', 'value' => true }], 'else' => [] }])
  12.times { i.update(0.05) }
  GameState.switch('401')
end

puts '== A7: Operanden-Quellen (XP 122) =='
def variable_lesen(cmd)
  i = Interpreter.new
  i.start([cmd.merge('cmd' => 'variable', 'name' => '900', 'op' => 'set')])
  12.times { i.update(0.05) }
  GameState.variable('900')
end
check('Figurwert als Operand') do
  variable_lesen({ 'source' => 'character', 'src' => 'waechter', 'param' => 'x' }) == 9.0
end
check('Heldenwert als Operand (Stufe)') do
  variable_lesen({ 'source' => 'actor', 'src' => 'arik', 'param' => 'level' }) == Party.held('arik').level.to_f
end
check('Spielzähler als Operand (Gold)') do
  variable_lesen({ 'source' => 'other', 'param' => 'gold' }) == Party.gold.to_f
end
check('Gegnerquelle ohne Gegner lässt die Variable stehen') do
  GameState.set_variable('900', 77.0)
  variable_lesen({ 'source' => 'enemy', 'enemy_slot' => 99, 'param' => 'hp' }) == 77.0
end
check('der Katalog-Name constant wirkt wie const') do
  variable_lesen({ 'source' => 'constant', 'value' => 12 }) == 12.0
end
check('unbekannter Heldenwert lässt die Variable stehen') do
  GameState.set_variable('900', 55.0)
  variable_lesen({ 'source' => 'actor', 'src' => 'arik', 'param' => 'quatsch' }) == 55.0
end
check('typisierte Schicht liest denselben Heldenwert') do
  motor = Struct.new(:ports).new(ports_fuer)
  wert = Rpg::EventCommands::Handlers::Values.quellenwert(
    Struct.new(:params).new({ 'source' => 'actor', 'actor_id' => 'arik', 'param' => 'level' }), motor
  )
  wert == Party.held('arik').level.to_f
end
check('typisierte Character-Bedingung liest über den Karten-Port') do
  ports = ports_fuer
  ports.map.character_value(target: 'event', event_id: 'waechter', param: 'x') == 9.0
end

puts '== A7-Nachzug: typisierte Schicht kann Spieler, Richtung und self =='
Rune::Player.pos = [0.0, 0.0, 0.0]
einzeln('set_event_location', { 'target' => 'player', 'x' => 4, 'y' => 6, 'direction' => 6 })
check('XP 202 über die typisierte Schicht versetzt den Spieler') do
  Rune::Player.position[0] == 4.0 && Rune::Player.position[2] == 6.0
end
wache.x = 1.0
wache.z = 1.0
einzeln('set_event_location', { 'target' => 'event', 'event_id' => 7, 'x' => 8, 'y' => 9 })
check('XP 202 über die typisierte Schicht versetzt ein benanntes Event') do
  wache.x == 8.0 && wache.z == 9.0
end
check('Katalog kennt die Blickrichtung von 202') do
  KATALOG.definition('set_event_location').fields.key?('direction')
end
check('Katalog-Quellen = Editor-Quellen (neun, mit self)') do
  KATALOG.definition('control_variables').fields['source'].values.size == 9 &&
    KATALOG.definition('control_variables').fields['source'].values.include?('self')
end
GameState.set_variable('910', 5.0)
GameState.set_variable('911', 9.0)
einzeln('control_variables', { 'from_id' => 910, 'to_id' => 911, 'operation' => 'add',
                               'source' => 'self', 'value' => 0 })
check("Quelle 'self' verdoppelt jede Zielvariable (typisiert)") do
  GameState.variable('910') == 10.0 && GameState.variable('911') == 18.0
end
aufzeichnung = Rpg::EventCommands::Ports::RecordingMapController.new
aufzeichnung.character_wert = 6.0
gefragt = aufzeichnung.character_value(target: 'event', event_id: 'waechter', param: 'direction')
check('RecordingMapController beantwortet die Figur-Frage und zeichnet sie auf') do
  gefragt == 6.0 && aufzeichnung.calls.last[:name] == 'character_value' &&
    aufzeichnung.calls.last[:param] == 'direction'
end

puts '== A7-Fix: der Interpreter reicht JEDEN Registry-Typ weiter =='
# Der Fall: in Ruby teilt ein leerer when-Zweig den Rumpf des nächsten nicht.
# Die 30 Etappe-48-Typen standen als leere Kette im Interpreter - nur der
# letzte lief, alle anderen wurden aus Karten-Events stillschweigend
# verschluckt (die Tests oben liefen über den typisierten Rpg-Interpreter).
# Darum hier der Weg über Interpreter#update, wie ihn ein Karten-Event nimmt.
$registry_gesehen = []
module EventRuntime
  class << self
    alias_method :ohne_protokoll, :execute
    def execute(cmd, interp)
      $registry_gesehen << cmd['cmd'].to_s
      ohne_protokoll(cmd, interp)
    end
  end
end

REGISTRY_TYPEN = %w[
  conditional_branch change_weapons change_armors change_windowskin
  change_battle_bgm change_battle_end_me scroll_map change_map_settings
  change_fog_color_tone change_fog_opacity show_animation change_transparent_flag
  wait_for_move_completion prepare_transition stop_se change_equipment
  change_actor_class change_actor_graphic change_enemy_hp change_enemy_sp
  change_enemy_state enemy_recover_all enemy_appearance enemy_transform
  show_battle_animation deal_damage force_action abort_battle game_over
  return_to_title_screen
].freeze

def durch_interpreter(cmd)
  i = Interpreter.new
  i.start([cmd])
  6.times { i.update(0.05) }
  i
end

Party.setup(Database.database)
MapEffects.reset!
REGISTRY_TYPEN.each { |typ| durch_interpreter({ 'cmd' => typ }) }
fehlend = REGISTRY_TYPEN - $registry_gesehen
check("alle #{REGISTRY_TYPEN.size} Registry-Typen erreichen EventRuntime (#{fehlend.join(', ')})") do
  fehlend.empty?
end

# Stichproben mit echter Wirkung - der Rumpf läuft nicht nur an.
durch_interpreter({ 'cmd' => 'change_weapons', 'weapon_id' => 'rune_blade', 'amount' => 3 })
gleich(3, Party.equipment_count('weapons', 'rune_blade'), 'change_weapons über den Interpreter (XP 127)')
durch_interpreter({ 'cmd' => 'change_armors', 'armor_id' => 'warded_cloak', 'amount' => 2 })
gleich(2, Party.equipment_count('armors', 'warded_cloak'), 'change_armors über den Interpreter (XP 128)')
durch_interpreter({ 'cmd' => 'change_fog_opacity', 'opacity' => 90 })
gleich(90, MapEffects.fog[:opacity], 'change_fog_opacity über den Interpreter (XP 206)')
durch_interpreter({ 'cmd' => 'change_map_settings', 'target' => 'battleback', 'asset_key' => 'bb/wald' })
gleich('bb/wald', MapEffects.battleback_key, 'change_map_settings über den Interpreter (XP 204)')
durch_interpreter({ 'cmd' => 'change_battle_bgm', 'bgm_key' => 'bgm/kampf' })
check('change_battle_bgm über den Interpreter (XP 241)') do
  $game_system.battle_bgm['name'].to_s == 'bgm/kampf'
end
GameState.set_switch('405', false)
durch_interpreter({ 'cmd' => 'conditional_branch', 'kind' => 'switch', 'switch_id' => '405',
                    'value' => false, 'then' => [{ 'cmd' => 'switch', 'name' => '405', 'value' => true }],
                    'else' => [] })
check('conditional_branch über den Interpreter nimmt den Dann-Zweig (XP 111)') { GameState.switch('405') }
$game_temp = RGSS::GameTemp.new   # game_over/return_to_title_screen haben Flags gesetzt

puts($fehler.zero? ? "EVENT-COMMANDS AN DER ENGINE OK (#{$pruefungen} Prüfungen, 0 Fehler)"
                   : "EVENT-COMMANDS AN DER ENGINE FEHLGESCHLAGEN (#{$fehler} von #{$pruefungen})")
exit($fehler.zero? ? 0 : 1)
