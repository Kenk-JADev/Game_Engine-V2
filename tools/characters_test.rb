#encoding: utf-8
# ============================================================================
#  A7: eine Adresse für Spielfiguren (XP 111/122/202) und Spielwerte als
#  Operand. Kopflos, ohne Engine:
#     ruby -I game/engine tools/characters_test.rb
#
#  Prüft: Figur finden (Spieler/dieses Event/Name/Nummer), Position und
#  Blickrichtung, Bildschirmnäherung, Versetzen - dazu Helden-/Gegnerwerte,
#  Figurwerte und Spielzähler als Operand.
# ============================================================================

ROOT = File.expand_path('..', __dir__)
$LOAD_PATH.unshift(File.join(ROOT, 'game', 'engine'))

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError, ScriptError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

# --- Minimal-Attrappe der Engine -------------------------------------------
module Rune
  @pos = [10.0, 0.2, 20.0]
  @yaw = 0.0
  class << self
    attr_accessor :pos, :yaw
  end

  module Player
    def self.position = Rune.pos
    def self.teleport(x, y, z) = (Rune.pos = [x, y, z])
  end

  module Camera
    def self.yaw = Rune.yaw
  end
end

module Graphics
  def self.width = 640
  def self.height = 480
end

FIGUR = Struct.new(:id, :name, :x, :z, :direction, :moved, keyword_init: true) do
  def move_to(nx, nz) = (self.moved = [nx, nz])
  def box_center = [x.to_f, 1.5, z.to_f]
end

WACHE = FIGUR.new(id: 3, name: 'Wache', x: 14.0, z: 20.0, direction: 6)
OHNE_BOX = Struct.new(:id, :name, :x, :z, :direction, keyword_init: true)
                  .new(id: 7, name: 'Bote', x: 2.0, z: 4.0, direction: 8)

module Game
  @resets = 0
  class << self
    attr_accessor :resets
  end
  def self.events = [WACHE]
  def self.npcs = [OHNE_BOX]
  def self.gy(_x, _z) = 0.5
  def self.reset_step_tracking = (self.resets += 1)
  def self.map_id = 4
end

module Party
  HELD = { 'id' => 'arik', 'name' => 'Arik', 'level' => 5, 'hp' => 40, 'mp' => 12,
           'max_hp' => 60, 'max_mp' => 20, 'exp' => 120, 'atk' => 9, 'agi' => 7,
           'spi' => 4, 'equipment' => { 'weapon' => 'schwert' } }
  def self.held(id) = id.to_s == 'arik' ? HELD : nil
  def self.actors = [HELD]
  def self.gold = 250
  def self.steps = 33
  def self.equipment_def(_kind, id)
    id == 'schwert' ? { 'id' => 'schwert', 'atk' => 12, 'str_plus' => 4 } : nil
  end
end

module Battle
  GEGNER = { 'hp' => 30, 'mp' => 5, 'max_hp' => 45, 'max_mp' => 8,
             'atk' => 11, 'def' => 6, 'spi' => 3, 'agi' => 9 }
  def self.enemy_slot(index) = index.to_i.zero? ? GEGNER : nil
end

module GameState
  def self.save_count = 2
end

# Ein lebender Kämpfer (Battle::Battler) kennt seine Werte selbst.
KAMPF_BATTER = Struct.new(:hp, :max_hp, :atk, keyword_init: true) do
  def state_bonus(_feld) = 0
end

require 'combat'
require 'characters'
require 'operands'

puts '== Figur finden =='
check('Spieler heisst player/spieler, leer gilt als Spieler') do
  Characters.find('player') == :spieler && Characters.find('SPIELER') == :spieler &&
    Characters.find('') == :spieler && Characters.find(nil) == :spieler
end
check('dieses Event ist der Besitzer') do
  Characters.find('this_event', WACHE).equal?(WACHE) &&
    Characters.find('0', WACHE).equal?(WACHE) && Characters.find('this_event').nil?
end
check('Name trifft Event und NPC ohne Groß/Klein') do
  Characters.find('wache').equal?(WACHE) && Characters.find('Bote').equal?(OHNE_BOX)
end
check('Nummer trifft die Event-ID') do
  Characters.find('3').equal?(WACHE) && Characters.find(7).equal?(OHNE_BOX)
end
check('unbekannte Figur ergibt nil') { Characters.find('niemand').nil? }

check('XP-Adresse: target nennt die Art, event_id die Figur') do
  Characters.adresse({ 'target' => 'event', 'event_id' => 'wache' }).equal?(WACHE) &&
    Characters.adresse({ 'target' => 'event', 'event_id' => 7 }).equal?(OHNE_BOX) &&
    Characters.adresse({ 'target' => 'player', 'event_id' => 'wache' }) == :spieler &&
    Characters.adresse({ 'target' => 'this_event' }, WACHE).equal?(WACHE) &&
    Characters.adresse({}) == :spieler &&
    Characters.adresse({ 'target' => 'event' }).nil? &&
    Characters.adresse({ 'character' => 'wache' }).equal?(WACHE) &&
    Characters.adresse({ 'src' => 'Bote' }).equal?(OHNE_BOX)
end

puts '== Position und Richtung =='
check('Spielerposition kommt aus der Engine') { Characters.position(:spieler) == [10.0, 0.2, 20.0] }
check('Event nutzt seine Box-Mitte') { Characters.position(WACHE) == [14.0, 1.5, 20.0] }
check('NPC ohne Box nutzt x/z und die Bodenhöhe') { Characters.position(OHNE_BOX) == [2.0, 0.5, 4.0] }
check('ohne Figur gibt es keine Position') { Characters.position(nil).nil? }
check('Blickrichtung: Event, NPC und Vorgabe 2') do
  Characters.direction(WACHE) == 6 && Characters.direction(OHNE_BOX) == 8 &&
    Characters.direction(Object.new) == 2
end

puts '== Figurwerte (XP 122 "Character") =='
check('x und y sind Kachelkoordinaten der Kartenebene') do
  Characters.wert(WACHE, 'x') == 14.0 && Characters.wert(WACHE, 'y') == 20.0 &&
    Characters.wert(WACHE, 'z') == 20.0
end
check('Höhe und Geländewert kommen aus der Box') do
  Characters.wert(WACHE, 'height') == 1.5 && Characters.wert(WACHE, 'terrain_id') == 2.0
end
check('direction liest die Blickrichtung') { Characters.wert(WACHE, 'direction') == 6.0 }
check('unbekannter Wert ergibt nil') do
  Characters.wert(WACHE, 'quatsch').nil? && Characters.wert(nil, 'x').nil?
end
check('Spieler steht in der Bildschirmmitte') do
  Characters.wert(:spieler, 'screen_x') == 320 && Characters.wert(:spieler, 'screen_y') == 240
end
check('Bildschirmnäherung: rechts vom Spieler = weiter rechts im Bild') do
  Characters.wert(WACHE, 'screen_x') == 320 + (4 * 32) &&
    Characters.wert(WACHE, 'screen_y') == 240
end
check('gedrehte Kamera dreht die Bildschirmlage mit') do
  Rune.yaw = Math::PI / 2
  wert = Characters.wert(WACHE, 'screen_y')
  Rune.yaw = 0.0
  wert == 240 - (4 * 32)
end

puts '== Versetzen (XP 202) =='
check('Spieler versetzen setzt auf den Boden und würfelt Schritte neu') do
  vorher = Game.resets
  ok = Characters.versetze(:spieler, 1.0, 2.0)
  ok && Rune.pos == [1.0, 0.7, 2.0] && Game.resets == vorher + 1
end
check('ohne Angabe bleibt die Achse stehen') do
  Characters.versetze(:spieler, nil, 5.0) && Rune.pos[0] == 1.0 && Rune.pos[2] == 5.0
end
check('Event versetzen setzt x/z und die Bewegung') do
  Characters.versetze(WACHE, 3.0, 4.0) && WACHE.x == 3.0 && WACHE.z == 4.0 && WACHE.moved == [3.0, 4.0]
end
check('Richtung wird nur gesetzt, wenn sie genannt ist') do
  Characters.versetze(WACHE, 3.0, 4.0, richtung: 8) && WACHE.direction == 8 &&
    Characters.versetze(WACHE, 3.0, 4.0) && WACHE.direction == 8
end
check('unbekannte Figur wird nicht versetzt') { Characters.versetze(nil, 1, 1) == false }

puts '== Heldenwerte als Operand =='
check('Stufe, HP, SP, MaxHP und EXP') do
  Operands.held_wert(Party::HELD, 'level') == 5.0 && Operands.held_wert(Party::HELD, 'hp') == 40.0 &&
    Operands.held_wert(Party::HELD, 'sp') == 12.0 && Operands.held_wert(Party::HELD, 'maxhp') == 60.0 &&
    Operands.held_wert(Party::HELD, 'exp') == 120.0
end
check('Angriff rechnet die Waffe mit ein') do
  # Combat.parameter: Waffen-atk (12) + str/2 (9*2+4=22 -> 11) + Σatk (12) = 35
  Operands.held_wert(Party::HELD, 'atk') == 35.0
end
check('XP-Namen und Rune3D-Namen treffen denselben Wert') do
  Operands.held_wert(Party::HELD, 'int') == Operands.held_wert(Party::HELD, 'spi') &&
    Operands.held_wert(Party::HELD, 'pdef') == Operands.held_wert(Party::HELD, 'def')
end
check('unbekannter Wert oder Held ergibt nil') do
  Operands.held_wert(Party::HELD, 'quatsch').nil? && Operands.held_wert(nil, 'hp').nil?
end

puts '== Gegnerwerte als Operand =='
check('HP/MaxSP kommen aus dem Kampfgegner') do
  Operands.gegner_wert(Battle::GEGNER, 'hp') == 30.0 &&
    Operands.gegner_wert(Battle::GEGNER, 'maxsp') == 8.0
end
check('Gegner haben keine Stufe') { Operands.gegner_wert(Battle::GEGNER, 'level').nil? }
check('Angriff aus Gegnerdaten rechnet XP-like (Grundwert + str/2)') do
  Operands.gegner_wert(Battle::GEGNER, 'atk') == 22.0
end
check('ein lebender Kämpfer liefert seine Werte selbst') do
  kaempfer = KAMPF_BATTER.new(hp: 12, max_hp: 40, atk: 11)
  Operands.gegner_wert(kaempfer, 'atk') == 11.0 && Operands.gegner_wert(kaempfer, 'hp') == 12.0 &&
    Operands.gegner_wert(kaempfer, 'maxhp') == 40.0
end

puts '== Spielzähler als Operand (XP 122 "Other") =='
check('Gold, Schritte, Partygröße, Kartennummer') do
  Operands.anderer_wert('gold') == 250.0 && Operands.anderer_wert('steps') == 33.0 &&
    Operands.anderer_wert('party_size') == 1.0 && Operands.anderer_wert('map_id') == 4.0
end
check('Speicherzähler und unbekannter Zähler') do
  Operands.anderer_wert('save_count') == 2.0 && Operands.anderer_wert('quatsch').nil?
end
check('Figurwert läuft über Characters') { Operands.figur_wert(WACHE, 'x') == 3.0 }

puts
puts($fail.zero? ? "CHARACTERS/OPERANDS OK (0 Fehler)" : "CHARACTERS/OPERANDS FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
