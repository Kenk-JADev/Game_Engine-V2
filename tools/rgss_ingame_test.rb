#encoding: utf-8
# ============================================================================
#  Ingame in 100 % RGSS - Vertragstest.
#
#     ruby -I game/engine tools/rgss_ingame_test.rb
#
#  Prüft die Naht zwischen XP-Defaultscripts und Engine, ohne Fenster/D3D:
#    1. Bewegung kommt als RGSS-Code: Input.dir4 -> Rune::Player.move_input
#    2. Sperren (Dialog, Interpreter, Route) frieren die Physik ein
#    3. Tempo stammt aus move_speed (XP 1..6), Shift rennt
#    4. Die XP-Karte fährt Engine#update_map_step genau einmal pro Frame
#    5. Menü/Speichern/Laden laufen über Game_FileSystem und die Engine-Slots
#    6. Der Schalter XP::Game.ingame_rgss = false stellt den alten Weg her
#
#  Die Engine-Bindungen sind Attrappen (aufgezeichnet). Exit 0 = grün.
# ============================================================================

$LOAD_PATH.unshift(File.join(File.expand_path('..', __dir__), 'game', 'engine'))

# ----------------------------------------------------------------- Attrappen
module Rune
  module Log
    def self.info(_m); end
    def self.warn(_m); end
    def self.error(_m); end
  end

  module Input
    @down = {}
    @pressed = {}
    class << self
      attr_accessor :down, :pressed
    end
    def self.down?(key) = !!@down[key]
    def self.pressed?(key) = !!@pressed[key]
  end

  module Camera
    @yaw = Math::PI
    class << self
      attr_accessor :yaw
    end
  end

  # Aufgezeichnete Physik: was das Script setzt, muss hier ankommen.
  module Player
    @position = [3.0, 0.0, 4.0]
    @calls = []
    @speed = nil
    @hold = nil

    class << self
      attr_reader :calls, :speed, :hold
      attr_accessor :position
    end

    def self.move_input(fwd, side, run)
      @calls << [:move_input, fwd, side, run]
    end

    def self.hold_moving=(value)
      @hold = value
      @calls << [:hold, value]
    end

    def self.speed=(value)
      @speed = value
      @calls << [:speed, value]
    end

    def self.wish_direction
      last = @calls.reverse.find { |c| c[0] == :move_input }
      return [0.0, 0.0] unless last

      fwd, side = last[1], last[2]
      fx = Math.sin(Rune::Camera.yaw)
      fz = Math.cos(Rune::Camera.yaw)
      [fx * fwd + Math.cos(Rune::Camera.yaw) * side,
       fz * fwd - Math.sin(Rune::Camera.yaw) * side]
    end

    def self.reset!
      @calls = []
      @speed = nil
      @hold = nil
      @position = [3.0, 0.0, 4.0]
    end
  end
end

require 'rgss_figure'
require 'xp_ingame_bridge'
require 'xp_menu_bridge'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError, ScriptError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

# ------------------------------------------------------------------- XP-Rumpf
# Der echte Ablauf braucht $game_*; hier ein minimaler XP-Spielzustand mit den
# Methoden, die die Brücke liest. Bewusst KEINE Nachbildung der ganzen
# Defaultscripts - geprüft wird nur die Naht.
class FakeInterpreter
  attr_accessor :running
  def initialize = @running = false
  def running? = @running
end

class FakeTemp
  attr_accessor :message_window_showing, :save_calling, :menu_calling, :battle_calling,
                :shop_calling, :name_calling, :debug_calling,
                :battle_troop_id, :battle_can_escape, :battle_can_lose, :battle_proc
  def initialize
    @message_window_showing = false
    @save_calling = false
    @battle_calling = @shop_calling = @name_calling = @menu_calling = @debug_calling = false
    @battle_troop_id = nil
    @battle_can_escape = @battle_can_lose = nil
    @battle_proc = nil
  end
end

class FakeSystem
  attr_accessor :map_interpreter, :encounter_disabled, :save_disabled, :menu_disabled
  def initialize
    @map_interpreter = FakeInterpreter.new
    @encounter_disabled = false
    @save_disabled = false
    @menu_disabled = false
  end
end

$game_temp = FakeTemp.new
$game_system = FakeSystem.new

# Input im XP-Sinn (rgss.rb-Verhalten, hier direkt auf Rune::Input).
module Input
  DOWN = 2; LEFT = 4; RIGHT = 6; UP = 8; A = 11; B = 12; C = 13

  def self.dir4
    return 2 if Rune::Input.down?(:down)
    return 4 if Rune::Input.down?(:left)
    return 6 if Rune::Input.down?(:right)
    return 8 if Rune::Input.down?(:up)

    0
  end

  def self.press?(button) = Rune::Input.down?(button == A ? :shift : :none)
  def self.trigger?(_button) = false
end

# Minimale Game_Character/Game_Player nach XP 018-022 (nur das Gelesene).
class Game_Character
  attr_accessor :move_route_forcing
  attr_reader :direction
  def initialize
    @move_route_forcing = false
    @direction = 2
    @move_speed = 4
    @anime_count = 0.0
    @pattern = 0
    @stop_count = 0
    @walk_anime = true
    @step_anime = false
    @original_pattern = 0
  end

  def move_speed=(v)
    @move_speed = v
  end
  def move_speed = @move_speed
  def anime_count = @anime_count

  def set_direction(d) = @direction = d
  def moving? = false
  def update_move = raise('XP update_move nicht ersetzt')
end

# Attrappe der Engine-Brücke (XPBoot.player_bridge!): `update` ist dort schon
# ersetzt und ruft update_move NICHT mehr - genau der Fall, den die Brücke
# abdecken muss. Der Rückfall (super) setzt nur den Bewegungsstatus.
class Game_Player < Game_Character
  attr_reader :x, :y

  def initialize
    super
    @x = 0.0
    @y = 0.0
    @real_x = 0
    @real_y = 0
    @encounter_count = 10
  end

  def update
    @a2_moving = false
  end
  def moving? = false
  # XP 022: der Begegnungs-Zähler wird pro Kachel heruntergezählt.
  def encounter_count = @encounter_count.to_i
  def make_encounter_count = (@encounter_count = 30)
  def decrease_encounter_count = (@encounter_count -= 1 if @encounter_count.to_i > 0)
end

# XP-Szene mit genau dem Aufruf aus 071.
module XP
  # Nur die Aufrufstellen aus 071 - die echten call_* setzen $scene und
  # spielen SE; hier reicht ein Merker.
  class Scene_Map
    def initialize
      @calls = 0
      @gerufene = []
    end
    def update
      @calls += 1
    end
    def calls = @calls
    def gerufene = @gerufene
    # Wie XP: jede call_*-Methode LOESCHT ihr Flag. Sonst würde die Karte
    # dasselbe Fenster jedes Frame erneut anfordern.
    %i[call_battle call_shop call_name call_menu call_save call_debug].each do |name|
      define_method(name) do
        @gerufene << name
        flag = :"#{name.to_s.sub('call_', '')}_calling"
        $game_temp.send("#{flag}=", false) if $game_temp.respond_to?("#{flag}=")
      end
    end
  end
end

# Engine-Attrappe für den Karten-Schritt.
module Game
  class << self
    attr_accessor :map_steps
  end
  @map_steps = 0
  def self.update_map_step
    @map_steps += 1
    true
  end
end

player = Game_Player.new
$game_player = player
XPIngameBridge.install!
XPMenuBridge.install!

puts '== 1. Bewegung ist RGSS-Code (Input.dir4 -> Engine) =='
Rune::Player.reset!
Rune::Input.down = { right: true }
player.update_move
check('rechts gedrückt -> move_input seitwärts') do
  c = Rune::Player.calls.find { |x| x[0] == :move_input }
  c && c[1].zero? && c[2] == 1.0
end
check('Richtung wird gesetzt') { player.direction == 6 }

Rune::Player.reset!
Rune::Input.down = { up: true }
player.update_move
check('oben gedrückt -> vorwärts') do
  c = Rune::Player.calls.find { |x| x[0] == :move_input }
  c && c[1] == 1.0 && c[2].zero?
end

Rune::Player.reset!
Rune::Input.down = {}
player.update_move
check('keine Taste -> keine Bewegung, kein Nachlauf') do
  Rune::Player.calls.none? { |x| x[0] == :move_input }
end
check('keine Taste -> Figur nicht eingefroren') { Rune::Player.hold == false }

puts '== 1b. Game_Player#update fährt die Steuerung selbst (Engine-Brücke ersetzt update) =='
Rune::Player.reset!
Rune::Input.down = { right: true }
player.update
check('update ohne XP-071-Aufruf setzt trotzdem move_input') do
  Rune::Player.calls.any? { |c| c[0] == :move_input && c[2] == 1.0 }
end
check('Position wird aus der Physik gespiegelt') do
  player.x == 3.0 && player.y == 4.0 && player.instance_variable_get(:@real_x) == 384
end
check('Kachel-Zähler läuft über die Strecke, nicht über die Zeit') do
  Rune::Player.position = [4.5, 0.0, 4.0]
  player.update
  player.instance_variable_get(:@encounter_count) == 9 &&
    XP::Game.ingame_stats[:tiles] == 1
end

puts '== 2. Sperren frieren die Physik ein =='
Rune::Player.reset!
$game_temp.message_window_showing = true
Rune::Input.down = { up: true }
player.update_move
check('Textfenster offen -> hold_moving, keine Eingabe') do
  Rune::Player.hold == true && Rune::Player.calls.none? { |x| x[0] == :move_input }
end
$game_temp.message_window_showing = false

Rune::Player.reset!
$game_system.map_interpreter.running = true
player.update_move
check('Interpreter läuft -> hold_moving') { Rune::Player.hold == true }
$game_system.map_interpreter.running = false

Rune::Player.reset!
player.move_route_forcing = true
player.update_move
check('Bewegungsroute -> hold_moving') { Rune::Player.hold == true }
player.move_route_forcing = false

puts '== 3. Tempo kommt aus move_speed (XP 1..6) =='
Rune::Player.reset!
Rune::Input.down = { up: true }
player.move_speed = 2
player.update_move
check('move_speed 2 -> 1.6 m/s') { (Rune::Player.speed - 1.6).abs < 1e-6 }
player.move_speed = 6
player.update_move
check('move_speed 6 -> 6.2 m/s') { (Rune::Player.speed - 6.2).abs < 1e-6 }
Rune::Input.down = { up: true, shift: true }
player.update_move
check('Shift rennt (move_input run=true)') do
  c = Rune::Player.calls.reverse.find { |x| x[0] == :move_input }
  c && c[3] == true
end
check('Gehtempo bleibt XP-konform (4 = 3.4)') { (RgssFigure.tempo(4) - 3.4).abs < 1e-6 }

puts '== 4. XP::Scene_Map fährt die Kartenlogik genau einmal =='
Game.map_steps = 0
$game_player = player
szene = XP::Scene_Map.new
szene.update
szene.update
check('zwei Frames -> zwei Karten-Schritte') { Game.map_steps == 2 }
check('XP-eigener Code lief nicht zusätzlich') { szene.calls.zero? }

XP::Game.ingame_rgss = false
szene2 = XP::Scene_Map.new
szene2.update
check('ingame_rgss = false -> XP-Code übernimmt wieder') do
  Game.map_steps == 2 && szene2.calls == 1
end
XP::Game.ingame_rgss = true

puts '== 4b. Die call_*-Weiche aus 071 bleibt (Menu/Save/Battle aus $game_temp) =='
$game_player = player
szene3 = XP::Scene_Map.new
$game_temp.menu_calling = true
szene3.update
check('menu_calling -> call_menu') { szene3.gerufene == [:call_menu] && $scene.nil? }
szene3.update
check('call_menu loescht das Flag (kein Dauerfeuer)') do
  szene3.gerufene == [:call_menu] && $game_temp.menu_calling == false
end
$game_temp.save_calling = true
szene3.update
check('save_calling -> call_save') { szene3.gerufene.last == :call_save && !$game_temp.save_calling }
$game_temp.battle_calling = true
szene3.update
check('battle_calling -> call_battle') { szene3.gerufene.last == :call_battle }
$game_temp.battle_calling = false
check('jedes Flag genau einmal bedient') { szene3.gerufene == %i[call_menu call_save call_battle] }

puts '== 4c. Begegnung wird nach der XP-Regel aus 071 vorgemerkt =='
module FakeMap
  def self.encounter_list = %w[goblin wolf]
end
$game_map = FakeMap
# update_map_step haelt die Karte an, wenn kein Spiel laeuft (Titelmodus).
Game.instance_variable_set(:@mode, :game)
$game_system.encounter_disabled = false
$game_player.instance_variable_set(:@encounter_count, 0)
szene4 = XP::Scene_Map.new
szene4.update
# Die Vormerkung wird im SELBEN Frame von call_battle abgeholt (XP 071) -
# geprüft wird darum der Truppenname und der Aufruf, nicht das (geleerte) Flag.
check('Zähler 0 + Liste -> battle_calling mit Truppenname') do
  %w[goblin wolf].include?($game_temp.battle_troop_id) && szene4.gerufene.include?(:call_battle)
end
check('Flucht erlaubt, Niederlage nicht (XP 071)') do
  $game_temp.battle_can_escape == true && $game_temp.battle_can_lose == false
end

$game_system.encounter_disabled = true
$game_player.instance_variable_set(:@encounter_count, 0)
szene4.update
check('encounter_disabled sperrt die Vormerkung') { $game_temp.battle_calling == false }
$game_system.encounter_disabled = false

$game_system.map_interpreter.running = true
szene4.update
check('laufender Interpreter sperrt die Vormerkung') { $game_temp.battle_calling == false }
$game_system.map_interpreter.running = false

$game_player.instance_variable_set(:@encounter_count, 5)
szene4.update
check('Zähler > 0: keine Vormerkung') { $game_temp.battle_calling == false }

puts '== 5. Spielstand über Game_FileSystem =='
gespeichert = []
geladen = []
$project_name = 'testprojekt'
module Project
  def self.save_info(name, slot)
    return nil unless name == 'testprojekt' && slot == 1

    { 'map' => 'dorf', 'time' => '00:12:30' }
  end
end
module Game
  def self.save_game(slot)
    $gespeichert << slot
    true
  end
  def self.load_game(slot)
    $geladen << slot
    true
  end
end
$gespeichert = gespeichert
$geladen = geladen

check('Slot 1 belegt, Slot 2 leer') do
  Game_FileSystem.save_exist?(1) && !Game_FileSystem.save_exist?(0)
end
check('Speichern geht an die Engine (Slot-Nummer)') do
  Game_FileSystem.save_game(2) && gespeichert == [2]
end
check('Laden eines leeren Slots schlägt fehl') { !Game_FileSystem.load_game(0) }
check('Laden eines belegten Slots lädt') { Game_FileSystem.load_game(1) && geladen == [1] }
check('Titelzeile nennt Karte und Zeit') do
  label = Game_FileSystem.slot_label(1)
  label.include?('dorf') && label.include?('00:12:30')
end
check('leerer Slot hat trotzdem einen Titel') { Game_FileSystem.slot_label(3).include?('Datei4') }

puts '== 5b. Speicherfenster zeigen die Projekt-Slots, nicht Marshal-Dateien =='
check('Spielzeit wird als HH:MM:SS gezeigt') do
  XPSaveSlotText.zeit_text(3725) == '01:02:05' && XPSaveSlotText.zeit_text(nil) == '00:00:00'
end
check('belegter Slot: Nummer, Zeit, Datum') do
  z = XPSaveSlotText.zeilen({ 'time' => 90, 'saved' => '2026-12-07 10:11', 'map' => 'dorf' }, 2)
  z == ['Datei3', '00:01:30', '2026-12-07 10:11']
end
check('leerer Slot: nur die Nummer') { XPSaveSlotText.zeilen(nil, 0) == ['Datei1'] }
check('Fensterklasse wird überschrieben (prepend)') do
  # Attrappe wie XP 045: Window_SaveFile ERBT von Window_Base und liest im
  # Konstruktor die Marshal-Datei. Die Attrappe wirft dabei EOFError - genau
  # der Fehler aus der CI ('089 - Main' starb an einer kaputten Save1.rxdata).
  module XP
    class Window_Base
      def initialize(x, y, w, h)
        @x = x
        @y = y
        @w = w
        @h = h
      end
      def width = @w
      def height = @h
      def contents = @contents
      def contents=(b)
        @contents = b
      end
      def normal_color = :normal
    end

    class Window_SaveFile < Window_Base
      def initialize(_i, _f)
        Marshal.load('')
      end
      def refresh; end
    end
  end
  XPMenuBridge.install!
  XP::Window_SaveFile.ancestors.include?(XPSaveFileWindow)
end

check('Fenster ueberlebt die fehlende Marshal-Datei (kein EOFError)') do
  # Beweis, dass die Brücke den XP-Konstruktor gar nicht erst aufruft: die
  # Attrappe oben würde werfen. Erwartet werden XPs Maße und der Slot-Index.
  class Bitmap
    attr_reader :w, :h
    def initialize(w, h)
      @w = w
      @h = h
    end
    def clear; end
    def draw_text(*_a); end
    # ::Rect, weil die Attrappe IM Namensraum Bitmap steht.
    def text_size(t) = ::Rect.new(0, 0, t.to_s.length * 8, 16)
    def font = (@font ||= Font.new)
  end
  class Font
    attr_accessor :color
  end
  class Rect
    attr_accessor :width, :height
    def initialize(x = 0, y = 0, w = 0, h = 0)
      @x = x
      @y = y
      @width = w
      @height = h
    end
  end
  # Slot 1 ist im Testprojekt belegt (siehe 5a) - das Fenster muss das aus
  # Game_FileSystem zeigen, obwohl es die Datei nicht liest.
  w = XP::Window_SaveFile.new(1, 'Save2.rxdata')
  w.instance_variable_get(:@file_index) == 1 && w.width == 640 &&
    w.contents.w == 608 && w.instance_variable_get(:@file_exist) == true
end

puts '== 5c. Titel-"Fortsetzen" fragt den Slot, nicht Save1.rxdata =='

check('FileTest-Probe nur im Titel aktiv (sonst echtes Dateisystem)') do
  # Save2.rxdata = Slot 1, im Testprojekt belegt; im Testbaum liegt keine
  # solche Datei -> im Titel true, ausserhalb false.
  innen = XPMenuBridge.save_probe { FileTest.exist?('Save2.rxdata') }
  aussen = FileTest.exist?('Save2.rxdata')
  # Fremde Namen (Karten, Daten) bleiben immer das echte Dateisystem.
  fremd = XPMenuBridge.save_probe { FileTest.exist?('game/main.rb') }
  innen == true && aussen == false && fremd == true
end
check('Probe kippt nach dem Block zurueck (Ausnahme inklusive)') do
  begin
    XPMenuBridge.save_probe { raise 'kaputt' }
  rescue RuntimeError
    nil
  end
  # Save9.rxdata gibt es nirgends - so bleibt der Check auch auf CRuby
  # gueltig, wo die kaputte Save1.rxdata im Wurzelverzeichnis liegt.
  XPMenuBridge.save_probe_active? == false && FileTest.exist?('Save9.rxdata') == false
end
check('Titel-Eintrag folgt dem Slot: alle leer -> gesperrt') do
  leer = Module.new do
    def self.projekt = 'testprojekt'
    def self.save_exist?(_slot) = false
    def self::MAX_SLOTS = 4
  end
  alt = ::Game_FileSystem
  Object.send(:remove_const, :Game_FileSystem)
  Object.const_set(:Game_FileSystem, leer)
  begin
    aktiv = XPMenuBridge.save_probe { FileTest.exist?('Save1.rxdata') }
    aktiv == false
  ensure
    Object.send(:remove_const, :Game_FileSystem)
    Object.const_set(:Game_FileSystem, alt)
  end
end
check('Scene_Title wird umhaengt (prepend durch install!)') do
  module XP
    class Scene_Title
      def main = [:titel]
    end
  end
  XPMenuBridge.install!
  # Zweiter install! darf nichts doppelt einhaengen.
  XPMenuBridge.install!
  XP::Scene_Title.ancestors.count(XPSceneTitleContinue) == 1
end

check('ohne Spieltaste gibt die Brücke die Bewegung wieder frei') do
  # Wichtig gegen "Spieler läuft nach dem Dialog weiter": hold_moving MUSS
  # zurückgesetzt werden, sobald keine Sperre mehr anliegt.
  $game_temp.message_window_showing = true
  player.update_move
  gesperrt = Rune::Player.hold == true
  $game_temp.message_window_showing = false
  player.update_move
  gesperrt && Rune::Player.hold == false
end

puts '== 6. XP-Scene_Save/Scene_Load nutzen Slot-Nummern =='
class Scene_Map; end
# XP-Klassen stehen im XP-Namensraum (XPBoot.load_scenes!). Die Brücke muss
# dorthin zurück, nicht in die Engine-Klasse gleichen Namens.
module XP
  class Scene_Menu
    def initialize(_index = 0); end
  end
end
module XP
  class Scene_Save
    def on_decision(_filename) = raise('nicht ersetzt')
  end
  class Scene_Load
    def on_decision(_filename) = raise('nicht ersetzt')
  end
end
XPMenuBridge.install!
# Restlicher XP-Rumpf für on_decision
$game_system.instance_variable_set(:@dummy, true)
class FakeSystem
  attr_accessor :save_se, :buzzer_se, :load_se
  def respond_to_missing?(*) = true
  def method_missing(*_a) = true
end
module FakeData
  def self.system = FakeSystem.new
end
$data_system = FakeData.system
$game_system.map_interpreter = FakeInterpreter.new

save_szene = XP::Scene_Save.new
$scene = nil
# XP: "SaveN.rxdata" ist 1-basiert, der Slot 0-basiert -> Slot 3 = Save4.
save_szene.on_decision('Save4.rxdata')
check('Scene_Save schreibt Slot 3 der Engine') { gespeichert == [2, 3] }
check('Scene_Save kehrt in die XP-Menüszene zurück, nicht in die Engine-Szene') do
  $scene.is_a?(XP::Scene_Menu)
end
check('Scene_Save prüft Slot-Existenz, nicht Dateien') do
  save_szene.file_exist?('Save2.rxdata') == true && save_szene.file_exist?('Save4.rxdata') == false
end
# $scene nil: load_game setzt die Karte (XP-Szene), nicht die alte Szene.
$scene = nil
load_szene = XP::Scene_Load.new
load_szene.on_decision('Save2.rxdata')
check('Scene_Load lädt Slot 1 (Save2) und setzt die Karte') do
  geladen == [1, 1] && $scene.is_a?(XP::Scene_Map)
end

puts '== 7. Zähler und Schalter =='
check('XP::Game reicht Unbekanntes an die Engine weiter (Game.scene)') do
  # Namensraum-Falle: Projekt-Scripts laufen per XP.module_eval, dort gewinnt
  # XP::Game gegen ::Game. In XP heisst das Engine-Modul aber Game.
  ::Game.define_singleton_method(:nur_im_test) { 42 } unless ::Game.respond_to?(:nur_im_test)
  XP::Game.respond_to?(:nur_im_test) && XP::Game.nur_im_test == 42
end
check('XP::Game meldet unbekannte Namen weiter als unbekannt') do
  !XP::Game.respond_to?(:gibt_es_wirklich_nicht) &&
    (begin
       XP::Game.gibt_es_wirklich_nicht
       false
     rescue NoMethodError
       true
     end)
end
check('ingame_rgss/ingame_stats bleiben eigene Methoden (kein Durchreichen)') do
  XP::Game.ingame_rgss? == true && XP::Game.ingame_stats.is_a?(Hash)
end

stats = XP::Game.ingame_stats
check('Spieler-Updates werden gezählt') { stats[:player].to_i.positive? }
check('Bewegungen werden gezählt') { stats[:moves].to_i.positive? }
check('Schritte werden gezählt') do
  player.increase_steps
  XP::Game.ingame_stats[:steps] == 1
end
XP::Game.ingame_reset!
check('ingame_reset! leert die Zähler') { XP::Game.ingame_stats.values.all?(&:zero?) }

puts($fail.zero? ? 'RGSS-INGAME-TEST OK (0 Fehler)' : "RGSS-INGAME-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
