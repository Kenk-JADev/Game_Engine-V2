#encoding: utf-8
# ============================================================================
#  Kopfloser Test für ROADMAP A8 / Schritt B-2: XP::Interpreter (063-069) als
#  echte RGSS-Befehlsausführung + XPCommandBridge (JSON->RGSS) + die dünne
#  Brücke im Engine-Interpreter.
#
#     ruby -I game/engine tools/xp_interpreter_test.rb
#  Exit-Code 0 = alles grün.
# ============================================================================

# --- Minimal-Attrappen der Engine-Schnittstelle (wie xp_boot_test) ---------
module Rune
  ROOT = File.expand_path('..', __dir__)
  module Log
    def self.info(_m) = nil
    def self.warn(m) = puts("WARN  #{m}")
    def self.error(m) = puts("ERROR #{m}")
  end
  module Player
    @pos = [0.0, 0.0, 0.0]
    class << self; attr_accessor :pos; end
    def self.teleport(x, y, z) = (self.pos = [x, y, z])
    def self.position = pos
  end
  module Camera
    @yaw = 0.0
    class << self; attr_accessor :yaw; end
  end
  module Sound
    def self.play(*) = nil
    def self.loop(*) = nil
    def self.stop(*) = nil
  end
  module Input
    @pressed = []; @down = []
    class << self; attr_accessor :pressed, :down; end
    def self.pressed?(k) = @pressed.include?(k)
    def self.down?(k) = @down.include?(k)
  end
  module Physics
    @solids = []
    class << self; attr_accessor :solids; end
    def self.solid_at?(*) = false
  end
  module Gfx
    def self.image(*) = true
    def self.picture(*) = nil
    def self.rect(*) = nil
    def self.text(*) = nil
    def self.forget_image(*) = nil
    def self.box(*) = nil
  end
  module Window
    def self.width = 640
    def self.height = 480
  end
end
module Game
  @map = { 'name' => 'T', 'terrain' => { 'width' => 120.0, 'height' => 90.0 } }
  @map_id = 'welt01'; @events = []; @npcs = []
  class << self; attr_accessor :map, :map_id, :events, :npcs; end
  def self.gy(_x, _z) = 0.0
  def self.set_sky(c) = (@sky = c)
  def self.reset_step_tracking = nil
end
module AudioFiles
  def self.play(*) = false
  def self.loop(*) = false
  def self.stop(*) = false
  def self.fade_ms(*) = false
end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
require 'state'
require 'issues'
require 'party'
require 'weather'
require 'fade'
require 'data'
require 'rgss'
require 'xp_boot'
require 'interpreter'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

# --- Boot: XP-Game_* + XP::Interpreter laden, $game_* setzen ---------------
RGSS.setup
check('XPBoot geladen (B-1)') { XPBoot.load! }
check('XP::Interpreter geladen (B-2)') { XPBoot.interpreter_loaded? && XP.const_defined?(:Interpreter) }
check('XPCommandBridge bereit') { XPCommandBridge.interpreter_ready? }
check('$game_switches ist S2-Wrapper') { $game_switches.is_a?(RGSS::GameSwitches) }
check('$game_variables ist S2-Wrapper') { $game_variables.is_a?(RGSS::GameVariables) }

# --- 1. XP::Interpreter führt RGSS-Listen direkt aus -----------------------
def ec(code, params = [], indent = 0) = RPG::EventCommand.new(code, indent, params)
def rgss_run(list)
  it = XP::Interpreter.new
  it.setup(list + [ec(0)], 0)
  300.times { it.update; break unless it.running? }
  it
end

GameState.reset!(Database.system)
XPCommandBridge.reset!
rgss_run([ec(121, [5, 5, 0])])
check('XP 121: Schalter 5 ON') { $game_switches[5] == true }
rgss_run([ec(122, [7, 7, 0, 0, 42])])
check('XP 122: Variable 7 = 42') { $game_variables[7] == 42.0 }
rgss_run([ec(122, [8, 8, 1, 0, 3])])
check('XP 122: Variable 8 += 3') { $game_variables[8] == 3.0 }
rgss_run([ec(125, [0, 0, 100])])
check('XP 125: Gold +100') { $game_party.gold == 100 }
rgss_run([ec(106, [4])])
it = XP::Interpreter.new
it.setup([ec(106, [4]), ec(0)], 0)
it.update
check('XP 106: Wait blockiert (running?)') { it.running? }

# --- 2. Brücke: Einzelbefehle (JSON -> RGSS -> XP::Interpreter) ------------
GameState.reset!(Database.system)
Party.setup({})
XPCommandBridge.reset!
XPCommandBridge.execute({ 'cmd' => 'switch', 'name' => 'kristall_aktiv', 'value' => true })
check('Brücke switch: GameState') { GameState.switch('kristall_aktiv') == true }
check('Brücke switch: $game_switches[name]') { $game_switches['kristall_aktiv'] == true }
XPCommandBridge.execute({ 'cmd' => 'toggle_switch', 'name' => 'kristall_aktiv' })
check('Brücke toggle_switch: aus') { GameState.switch('kristall_aktiv') == false }
XPCommandBridge.execute({ 'cmd' => 'variable', 'name' => 'kristalle', 'value' => 7 })
check('Brücke variable set') { GameState.variable('kristalle') == 7.0 }
XPCommandBridge.execute({ 'cmd' => 'variable', 'name' => 'kristalle', 'op' => 'add', 'value' => 3 })
check('Brücke variable add') { GameState.variable('kristalle') == 10.0 }
XPCommandBridge.execute({ 'cmd' => 'variable', 'name' => 'kristalle', 'op' => 'mul', 'value' => 2 })
check('Brücke variable mul') { GameState.variable('kristalle') == 20.0 }
XPCommandBridge.execute({ 'cmd' => 'gold', 'amount' => 100 })
check('Brücke gold +100') { Party.gold == 100 }
XPCommandBridge.execute({ 'cmd' => 'gold', 'amount' => -30 })
check('Brücke gold -30') { Party.gold == 70 }
XPCommandBridge.execute({ 'cmd' => 'item', 'name' => 'heiltrank', 'count' => 2 })
check('Brücke item +2') { Party.item_count('heiltrank') == 2 }
XPCommandBridge.execute({ 'cmd' => 'item', 'name' => 'heiltrank', 'take' => 1 })
check('Brücke item -1') { Party.item_count('heiltrank') == 1 }

# --- 3. Brücke: Registry Name<->ID -----------------------------------------
XPCommandBridge.reset!
id = XPCommandBridge.switch_id('tor')
check('Registry: stabile Switch-ID') { XPCommandBridge.switch_id('tor') == id }
check('Registry: ID->Name') { XPCommandBridge.switch_name(id) == 'tor' }
XPCommandBridge.execute({ 'cmd' => 'switch', 'name' => 'tor', 'value' => true })
check('Registry: $game_switches[id] trifft Namen') { $game_switches[id] == true && GameState.switch('tor') == true }
vid = XPCommandBridge.variable_id('zaehler')
XPCommandBridge.execute({ 'cmd' => 'variable', 'name' => 'zaehler', 'value' => 9 })
check('Registry: $game_variables[id] trifft Namen') { $game_variables[vid] == 9.0 && GameState.variable('zaehler') == 9.0 }

# --- 4. Brücke: Listen mit Verzweigung + Schleife --------------------------
GameState.reset!(Database.system)
XPCommandBridge.reset!
liste = [
  { 'cmd' => 'switch', 'name' => 'tor', 'value' => true },
  { 'cmd' => 'if_switch', 'name' => 'tor', 'value' => true,
    'then' => [{ 'cmd' => 'variable', 'name' => 'ergebnis', 'value' => 1 }],
    'else' => [{ 'cmd' => 'variable', 'name' => 'ergebnis', 'value' => 2 }] },
  { 'cmd' => 'variable', 'name' => 'zaehler', 'value' => 0 },
  { 'cmd' => 'loop', 'commands' => [
    { 'cmd' => 'variable', 'name' => 'zaehler', 'op' => 'add', 'value' => 1 },
    { 'cmd' => 'if_variable', 'name' => 'zaehler', 'op' => '>=', 'value' => 5,
      'then' => [{ 'cmd' => 'break' }] }
  ] }
]
XPCommandBridge.run(liste)
check('Liste: if_switch dann-Zweig') { GameState.variable('ergebnis') == 1.0 }
check('Liste: Schleife bricht bei 5') { GameState.variable('zaehler') == 5.0 }

# else-Zweig
XPCommandBridge.reset!
XPCommandBridge.run([
  { 'cmd' => 'if_switch', 'name' => 'nie', 'value' => true,
    'then' => [{ 'cmd' => 'variable', 'name' => 'wahl', 'value' => 1 }],
    'else' => [{ 'cmd' => 'variable', 'name' => 'wahl', 'value' => 2 }] }
])
check('Liste: if_switch sonst-Zweig') { GameState.variable('wahl') == 2.0 }

# if_variable Vergleich + if_gold
XPCommandBridge.reset!
XPCommandBridge.run([
  { 'cmd' => 'variable', 'name' => 'x', 'value' => 10 },
  { 'cmd' => 'if_variable', 'name' => 'x', 'op' => '>', 'value' => 5,
    'then' => [{ 'cmd' => 'variable', 'name' => 'groesser', 'value' => 1 }] },
  { 'cmd' => 'gold', 'amount' => 50 },
  { 'cmd' => 'if_gold', 'op' => '>=', 'value' => 50,
    'then' => [{ 'cmd' => 'variable', 'name' => 'reich', 'value' => 1 }] }
])
check('Liste: if_variable >') { GameState.variable('groesser') == 1.0 }
check('Liste: if_gold >=') { GameState.variable('reich') == 1.0 }

# --- 5. to_rgss Struktur (Einzug + Verzweigungs-Codes) ---------------------
XPCommandBridge.reset!
rgss = XPCommandBridge.to_rgss([
  { 'cmd' => 'switch', 'name' => 'a', 'value' => true },
  { 'cmd' => 'if_switch', 'name' => 'a', 'value' => true,
    'then' => [{ 'cmd' => 'wait', 'seconds' => 1 }] }
])
check('to_rgss: Codes 121/111/106/411/412/0') { rgss.map(&:code) == [121, 111, 106, 411, 412, 0] }
check('to_rgss: Einzug then=1') { rgss[2].indent == 1 }
check('to_rgss: Einzug Else/End=0') { rgss[3].indent.zero? && rgss[4].indent.zero? }
loop_rgss = XPCommandBridge.to_rgss([
  { 'cmd' => 'loop', 'commands' => [{ 'cmd' => 'break' }] }
])
check('to_rgss: Schleife 112/113/413/0') { loop_rgss.map(&:code) == [112, 113, 413, 0] }
check('to_rgss: Schleifenkörper Einzug=1') { loop_rgss[1].indent == 1 }

# --- 6. Engine-Interpreter delegiert an die Brücke -------------------------
GameState.reset!(Database.system)
Party.setup({})
XPCommandBridge.reset!
interp = Interpreter.new
interp.start([
  { 'cmd' => 'switch', 'name' => 'engine_tor', 'value' => true },
  { 'cmd' => 'variable', 'name' => 'engine_x', 'value' => 4 },
  { 'cmd' => 'variable', 'name' => 'engine_x', 'op' => 'add', 'value' => 6 },
  { 'cmd' => 'gold', 'amount' => 25 },
  { 'cmd' => 'item', 'name' => 'heiltrank', 'count' => 3 }
])
30.times { interp.update(0.016); break unless interp.running? }
check('Engine delegiert switch') { GameState.switch('engine_tor') == true }
check('Engine delegiert variable set+add') { GameState.variable('engine_x') == 10.0 }
check('Engine delegiert gold') { Party.gold == 25 }
check('Engine delegiert item') { Party.item_count('heiltrank') == 3 }
check('Engine: Registry-Name auflösbar') { $game_switches[XPCommandBridge.switch_id('engine_tor')] == true }

# Engine-Fallback für komplexe Variablen-Quelle (random) bleibt Engine-Sache
XPCommandBridge.reset!
interp2 = Interpreter.new
interp2.start([{ 'cmd' => 'variable', 'name' => 'wurf', 'op' => 'set', 'source' => 'random', 'value' => 6 }])
10.times { interp2.update(0.016); break unless interp2.running? }
check('Engine-Fallback: random-Quelle funktioniert') { GameState.variable('wurf') >= 0 && GameState.variable('wurf') < 6 }

# --- 7. A7: neue Quellen, Character-Bedingung und XP 202 in der Brücke -----
XPCommandBridge.reset!
held = XPCommandBridge.variable_command({ 'cmd' => 'variable', 'name' => 'stufe', 'op' => 'set',
                                          'source' => 'actor', 'src' => 'arik', 'param' => 'level' })
check('A7 Brücke: Heldenquelle wird XP-Operandtyp 4') do
  held.code == 122 && held.parameters[3] == 4 && held.parameters[5] == 0
end
figur = XPCommandBridge.variable_command({ 'cmd' => 'variable', 'name' => 'ort', 'op' => 'set',
                                           'source' => 'character', 'src' => 'this_event', 'param' => 'x' })
check('A7 Brücke: Figurquelle wird XP-Operandtyp 6') do
  figur.code == 122 && figur.parameters[3] == 6 && figur.parameters[4] == 0 && figur.parameters[5] == 0
end
zaehler = XPCommandBridge.variable_command({ 'cmd' => 'variable', 'name' => 'g', 'op' => 'set',
                                             'source' => 'other', 'param' => 'gold' })
check('A7 Brücke: Spielzähler wird XP-Operandtyp 7') do
  zaehler.code == 122 && zaehler.parameters[3] == 7 && zaehler.parameters[4] == 2
end
check('A7 Brücke: self bleibt Engine-Sache') do
  XPCommandBridge.variable_command({ 'cmd' => 'variable', 'name' => 'x', 'op' => 'set',
                                     'source' => 'self' }).nil?
end
check('A7 Brücke: constant gilt als Konstante') do
  XPCommandBridge.variable_command({ 'cmd' => 'variable', 'name' => 'x', 'op' => 'set',
                                     'source' => 'constant', 'value' => 3 }).parameters[3] == 0
end
ort = XPCommandBridge.location_command({ 'cmd' => 'set_event_location', 'target' => 'player',
                                         'x' => 4, 'y' => 5, 'direction' => 6 })
check('A7 Brücke: XP 202 mit Spieleradresse -1') do
  ort.code == 202 && ort.parameters == [-1, 0, 4.0, 5.0, 6]
end
check('A7 Brücke: benannte Events bleiben Engine-Sache') do
  XPCommandBridge.location_command({ 'cmd' => 'set_event_location', 'target' => 'event',
                                     'event_id' => 'Wache', 'x' => 1, 'y' => 1 }).nil?
end
check('A7 Brücke: relatives Versetzen bleibt Engine-Sache') do
  XPCommandBridge.location_command({ 'cmd' => 'move_player', 'x' => 1, 'z' => 1,
                                     'relative' => true }).nil?
end
zweig = XPCommandBridge.to_rgss([
  { 'cmd' => 'conditional_branch', 'kind' => 'switch', 'switch_id' => 'tor', 'value' => true,
    'then' => [{ 'cmd' => 'variable', 'name' => 'drin', 'value' => 1 }], 'else' => [] }
])
check('A7 Brücke: conditional_branch bekommt 111/411/412') do
  zweig.map(&:code) == [111, 122, 411, 412, 0] && zweig[1].indent == 1
end
richtung = XPCommandBridge.branch_command({ 'kind' => 'character', 'character' => 'this_event',
                                            'param' => 'direction', 'value' => 6 })
check('A7 Brücke: Character-Bedingung wird XP-Art 6') do
  richtung.code == 111 && richtung.parameters == [6, 0, 6]
end
check('A7 Brücke: andere Figurwerte bleiben Engine-Sache') do
  XPCommandBridge.branch_command({ 'kind' => 'character', 'character' => 'this_event',
                                   'param' => 'x', 'value' => 6 }).nil?
end

puts
if $fail.zero?
  puts "XP-INTERPRETER-TEST OK (#{$fail} Fehler)"
  exit 0
else
  puts "XP-INTERPRETER-TEST FEHLGESCHLAGEN (#{$fail} Fehler)"
  exit 1
end