#encoding: utf-8
# ============================================================================
#  A6-Integration: Elemente, Treffer/Ausweichen, Ausrüstung und Zustands-
#  Folgewirkungen an der echten Battle-/Party-Logik mit nativen Attrappen.
#     ruby -I game/engine tools/battle_a6_test.rb
# ============================================================================

module Rune
  module Log
    def self.info(_m); end
    def self.warn(_m); end
  end
  module Input
    @pressed_edges = []
    class << self
      attr_accessor :pressed_edges
    end
    def self.pressed?(key) = @pressed_edges.include?(key)
  end
  module Sound
    def self.play(*_a); end
  end
  module Player
    def self.position = [0.0, 0.0, 0.0]
  end
  module Window
    def self.width = 1280
    def self.height = 720
  end
  module Gfx
    def self.box(*_a); end
  end
end

module UI
  TEXT = 0xffffff
  TEXT_DIM = 0x999999
  ACCENT = 0x00ffff
  PANEL = 0x111111
  DANGER = 0xff0000
  def self.panel(*_a); end
  def self.text(*_a); end
  def self.abdunkeln(*_a); end
end

module Game
  def self.gy(*_a) = 0.0
end
module Issues
  def self.report(*_a); end
end

module Database
  DB = {
    'gold' => 0,
    'actors' => [
      { 'id' => 'a', 'name' => 'Anna', 'hp' => 200, 'mp' => 50,
        'atk' => 10, 'def' => 8, 'spi' => 10, 'agi' => 8 }
    ],
    'items' => [],
    'weapons' => [
      { 'id' => 'klinge', 'name' => 'Klinge', 'kind' => 'weapon', 'atk' => 12,
        'element_set' => ['feuer'] }
    ],
    'armors' => [
      { 'id' => 'mantel', 'name' => 'Mantel', 'kind' => 'armor', 'def' => 6, 'eva' => 25 }
    ],
    'enemies' => [
      { 'id' => 'neutral', 'name' => 'Neutral', 'hp' => 500, 'atk' => 1, 'def' => 0, 'agi' => 1 },
      { 'id' => 'schwach', 'name' => 'Schwach', 'hp' => 500, 'atk' => 1, 'def' => 0, 'agi' => 1,
        'element_ranks' => { 'feuer' => 'A' } },
      { 'id' => 'immun', 'name' => 'Immun', 'hp' => 500, 'atk' => 1, 'def' => 0, 'agi' => 1,
        'element_ranks' => { 'feuer' => 'E' } },
      { 'id' => 'absorber', 'name' => 'Absorber', 'hp' => 500, 'atk' => 1, 'def' => 0, 'agi' => 1,
        'element_ranks' => { 'feuer' => 'F' } },
      { 'id' => 'flink', 'name' => 'Flink', 'hp' => 500, 'atk' => 1, 'def' => 0, 'agi' => 1,
        'eva' => 10 },
      { 'id' => 'blind', 'name' => 'Blind', 'hp' => 500, 'atk' => 1, 'def' => 0, 'agi' => 1,
        'hit' => 0 }
    ],
    'troops' => [{ 'id' => 'eins', 'name' => 'Eins', 'enemies' => %w[neutral] }],
    # B5: leer = keine Einschränkung. Die B5-Prüfungen füllen die Liste und
    # leeren sie wieder (die äußere Datenbank ist eingefroren, die Liste nicht).
    'classes' => [],
    'animations' => [{ 'id' => 2, 'name' => 'Feuer', 'color' => 0xFF7A2A }],
    'skills' => [
      { 'id' => 'feuer', 'name' => 'Feuer', 'kind' => 'damage', 'scope' => 'enemy',
        'mp' => 0, 'power' => 20, 'element_set' => ['feuer'] },
      { 'id' => 'hieb', 'name' => 'Hieb', 'kind' => 'damage', 'scope' => 'enemy',
        'mp' => 0, 'power' => 20, 'physical' => true },
      { 'id' => 'fluch', 'name' => 'Fluch', 'kind' => 'buff', 'scope' => 'enemy',
        'mp' => 0, 'state' => 'schlaf', 'state_rate' => 1.0, 'turns' => 3 },
      { 'id' => 'segensbruch', 'name' => 'Segensbruch', 'kind' => 'buff', 'scope' => 'enemy',
        'mp' => 0, 'state' => 'gift', 'state_rate' => 1.0, 'turns' => 3,
        'minus_state_set' => ['regen'] }
    ],
    'states' => [
      { 'id' => 'schlaf', 'name' => 'Schlaf', 'kind' => 'sleep', 'restriction' => 2,
        'turns' => 3, 'rating' => 8, 'cant_evade' => true, 'shock_release_prob' => 100 },
      { 'id' => 'wut', 'name' => 'Wut', 'kind' => 'atk_up', 'power' => 6, 'turns' => 3,
        'rating' => 4, 'minus_state_set' => ['schlaf'] },
      { 'id' => 'gift', 'name' => 'Gift', 'kind' => 'poison', 'power' => 5, 'turns' => 3,
        'rating' => 5 },
      { 'id' => 'regen', 'name' => 'Regen', 'kind' => 'regen', 'power' => 5, 'turns' => 3,
        'rating' => 3 },
      { 'id' => 'immunstaub', 'name' => 'Immunstaub', 'kind' => 'def_up', 'power' => 1,
        'turns' => 3, 'rating' => 1 }
    ]
  }.freeze
  def self.database = DB
end

class TestBattleTemp
  attr_accessor :in_battle, :gameover
  def initialize
    @in_battle = false
    @gameover = false
  end
end
$game_temp = TestBattleTemp.new

$LOAD_PATH.unshift(File.expand_path('../game/engine', __dir__))
require 'party'
require 'battle'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError, ScriptError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

def reset
  Battle.abort! if Battle.active?
  Party.setup(Database.database)
  $game_temp = TestBattleTemp.new
  Rune::Input.pressed_edges = []
  Battle.start('eins')
end

def gegner(id)
  defi = Database.database['enemies'].find { |e| e['id'] == id }
  Battle::Battler.new(id: id, name: defi['name'], hp: defi['hp'],
                      atk: defi['atk'], def_: defi['def'], agi: defi['agi'],
                      actor: false, defi: defi)
end

# Deterministisch: Battle.rand wird ohne Argumente gerufen (Anteil 0..1).
def mit_wurf(wert)
  Battle.singleton_class.send(:define_method, :rand) { wert }
  yield
ensure
  Battle.singleton_class.send(:remove_method, :rand) if
    Battle.singleton_class.instance_methods(false).include?(:rand)
end

puts '== A6: Element-Ränge im Kampf =='
check('Feuer auf Schwach (A) verdoppelt den Schaden') do
  reset
  held = Battle.actors[0]
  skill = Battle.skill_def('feuer')
  neutral, schwach = gegner('neutral'), gegner('schwach')
  mit_wurf(0.5) do
    Battle.wende_skill_an(held, skill, neutral)
    Battle.wende_skill_an(held, skill, schwach)
  end
  n = 500 - neutral.hp
  s = 500 - schwach.hp
  n.positive? && s == n * 2
end
check('Feuer auf Immun (E) wirkt nicht') do
  reset
  ziel = gegner('immun')
  mit_wurf(0.5) { Battle.wende_skill_an(Battle.actors[0], Battle.skill_def('feuer'), ziel) }
  ziel.hp == 500
end
check('Feuer auf Absorber (F) heilt statt zu schaden') do
  reset
  ziel = gegner('absorber')
  ziel.hp = 300
  mit_wurf(0.5) { Battle.wende_skill_an(Battle.actors[0], Battle.skill_def('feuer'), ziel) }
  ziel.hp > 300
end
check('Fertigkeit ohne Element bleibt neutral') do
  reset
  schwach = gegner('schwach')
  mit_wurf(0.5) { Battle.wende_skill_an(Battle.actors[0], Battle.skill_def('hieb'), schwach) }
  (500 - schwach.hp).positive? && (500 - schwach.hp) < 40
end

puts '== A6: Treffer und Ausweichen =='
check('Anwender mit hit 0 verfehlt immer') do
  reset
  blind = gegner('blind')
  ziel = Battle.actors[0]
  hp0 = ziel.hp
  mit_wurf(0.5) { Battle.angriff(blind, ziel, gegner: true) }
  ziel.hp == hp0
end
check('Ziel mit eva 10 (40 %) weicht bei Wurf 0 aus') do
  reset
  flink = gegner('flink')
  mit_wurf(0.0) { Battle.angriff(Battle.actors[0], flink) }
  flink.hp == 500
end
check('dasselbe Ziel wird bei Wurf 0.99 getroffen (über 40 %)') do
  reset
  flink = gegner('flink')
  mit_wurf(0.99) { Battle.angriff(Battle.actors[0], flink) }
  flink.hp < 500
end
check('körperliche Fertigkeit kann ausgewichen werden') do
  reset
  flink = gegner('flink')
  mit_wurf(0.0) { Battle.wende_skill_an(Battle.actors[0], Battle.skill_def('hieb'), flink) }
  flink.hp == 500
end
check('Schlaf (cant_evade) hebt das Ausweichen auf') do
  reset
  flink = gegner('flink')
  flink.add_state('schlaf')
  mit_wurf(0.0) { Battle.angriff(Battle.actors[0], flink) }
  flink.hp < 500
end

puts '== A6: Ausrüstung wirkt =='
check('ohne Ausrüstung gilt der Basiswert') do
  reset
  Battle.actors[0].atk == 10
end
check('Waffe erhöht atk und bringt ihr Element mit') do
  reset
  Party.change_equipment('a', 'weapon', 'klinge')
  held = Battle.actors[0]
  held.atk > 10 && Battle.elemente_von(held) == ['feuer']
end
check('Rüstung erhöht def und eva') do
  reset
  Party.change_equipment('a', 'armor', 'mantel')
  held = Battle.actors[0]
  held.def > 8 && held.eva == 25
end
check('Waffenelement wirkt auf den Angriff') do
  reset
  Party.change_equipment('a', 'weapon', 'klinge')
  schwach = gegner('schwach')
  neutral = gegner('neutral')
  mit_wurf(0.5) do
    Battle.angriff(Battle.actors[0], neutral)
    Battle.angriff(Battle.actors[0], schwach)
  end
  (500 - schwach.hp) > (500 - neutral.hp)
end

puts '== A6: Zustandsfolgen, Rang und Abschütteln =='
check('minus_state_set einer Fertigkeit hebt einen Zustand auf') do
  reset
  ziel = gegner('neutral')
  ziel.add_state('regen')
  mit_wurf(0.5) { Battle.wende_skill_an(Battle.actors[0], Battle.skill_def('segensbruch'), ziel) }
  !ziel.state?('regen') && ziel.state?('gift')
end
check('minus_state_set eines Zustands weckt aus Schlaf') do
  reset
  ziel = gegner('neutral')
  ziel.add_state('schlaf')
  Battle.folg_zustaende(Battle.state_def('wut'), ziel)
  !ziel.state?('schlaf')
end
check('main_state liefert den höchsten Rang (rating)') do
  reset
  ziel = gegner('neutral')
  ziel.add_state('regen')
  ziel.add_state('schlaf')
  ziel.main_state['id'] == 'schlaf'
end
check('shock_release_prob löst den Zustand bei einem Treffer') do
  reset
  ziel = gegner('neutral')
  ziel.add_state('schlaf')
  mit_wurf(0.5) { Battle.angriff(Battle.actors[0], ziel) }
  !ziel.state?('schlaf')
end
check('Zustandsrang F macht immun gegen den Zustand') do
  reset
  ziel = Battle::Battler.new(id: 'x', name: 'X', hp: 100, actor: false,
                              defi: { 'state_ranks' => { 'schlaf' => 'F' } })
  skill = Battle.skill_def('fluch')
  mit_wurf(0.0) { Battle.wende_skill_an(Battle.actors[0], skill, ziel) }
  !ziel.state?('schlaf')
end
check('Zustandsrang A lässt den Zustand immer wirken') do
  reset
  ziel = Battle::Battler.new(id: 'y', name: 'Y', hp: 100, actor: false,
                              defi: { 'state_ranks' => { 'schlaf' => 'A' } })
  mit_wurf(0.99) { Battle.wende_skill_an(Battle.actors[0], Battle.skill_def('fluch'), ziel) }
  ziel.state?('schlaf')
end

puts '== A6: Gegner-Aktionstabelle im Kampf =='
def ki_gegner(aktionen, hp: 500, max_hp: 500)
  defi = { 'id' => 'ki', 'name' => 'KI', 'hp' => max_hp, 'atk' => 20, 'def' => 0,
           'agi' => 1, 'actions' => aktionen }
  Battle::Battler.new(id: 'ki', name: 'KI', hp: hp, max_hp: max_hp, atk: 20,
                      def_: 0, agi: 1, actor: false, defi: defi)
end

check('ohne actions greift der einfache Angriff') do
  reset
  g = ki_gegner(nil)
  ziel_hp = Battle.actors[0].hp
  mit_wurf(0.5) { Battle.gegner_zug(g) }
  Battle.actors[0].hp < ziel_hp
end
check('basic guard setzt Wache') do
  reset
  g = ki_gegner([{ 'kind' => 'basic', 'basic' => 'guard', 'rating' => 5 }])
  Battle.gegner_zug(g)
  g.guarding?
end
check('basic escape verbirgt den Gegner') do
  reset
  g = ki_gegner([{ 'kind' => 'basic', 'basic' => 'escape', 'rating' => 5 }])
  Battle.gegner_zug(g)
  g.hidden
end
check('basic nothing lässt die Helden unversehrt') do
  reset
  g = ki_gegner([{ 'kind' => 'basic', 'basic' => 'nothing', 'rating' => 5 }])
  hp0 = Battle.actors[0].hp
  Battle.gegner_zug(g)
  Battle.actors[0].hp == hp0
end
check('skill wirkt auf einen Helden') do
  reset
  g = ki_gegner([{ 'kind' => 'skill', 'skill' => 'feuer', 'rating' => 5 }])
  hp0 = Battle.actors[0].hp
  mit_wurf(0.5) { Battle.gegner_zug(g) }
  Battle.actors[0].hp < hp0
end
check('HP-Bedingung wählt die Fertigkeit nur unter 50 %') do
  reset
  aktionen = [{ 'kind' => 'basic', 'basic' => 'nothing', 'rating' => 5 },
              { 'kind' => 'skill', 'skill' => 'feuer', 'rating' => 9,
                'condition' => 'hp', 'param1' => 0, 'param2' => 50 }]
  voll = ki_gegner(aktionen)
  hp0 = Battle.actors[0].hp
  mit_wurf(0.5) { Battle.gegner_zug(voll) }
  unveraendert = Battle.actors[0].hp == hp0
  halb = ki_gegner(aktionen, hp: 100, max_hp: 500)
  mit_wurf(0.5) { Battle.gegner_zug(halb) }
  unveraendert && Battle.actors[0].hp < hp0
end
check('unbekannte Fertigkeit fällt auf Angriff zurück') do
  reset
  g = ki_gegner([{ 'kind' => 'skill', 'skill' => 'gibtsnicht', 'rating' => 5 }])
  hp0 = Battle.actors[0].hp
  mit_wurf(0.5) { Battle.gegner_zug(g) }
  Battle.actors[0].hp < hp0
end
check('Heilung der eigenen Reihe trifft keinen Helden') do
  reset
  Database.database['skills'] << { 'id' => 'gheal', 'name' => 'GHeil', 'kind' => 'heal',
                                   'scope' => 'ally', 'mp' => 0, 'power' => 30 }
  g = ki_gegner([{ 'kind' => 'skill', 'skill' => 'gheal', 'rating' => 5 }], hp: 100)
  Battle.enemies << g   # Heilung sucht den schwächsten eigenen Kämpfer
  hp0 = Battle.actors[0].hp
  Battle.gegner_zug(g)
  Database.database['skills'].reject! { |s| s['id'] == 'gheal' }
  Battle.actors[0].hp == hp0 && g.hp > 100
end

puts '== A6: Animationen (animation1_id / animation2_id) =='
check('Fertigkeit liefert ihre eigenen Animations-IDs') do
  reset
  ids = Battle.animations_ids(Battle.actors[0], { 'animation1_id' => 3, 'animation2_id' => 4 })
  ids == [3, 4]
end
check('ohne Fertigkeit gelten die IDs des Kämpfers') do
  reset
  g = ki_gegner([])
  g.defi['animation1_id'] = 1
  g.defi['animation2_id'] = 2
  Battle.animations_ids(g) == [1, 2]
end
check('Waffen-Animation hat Vorrang vor dem Kämpfer') do
  reset
  Database.database['weapons'].first['animation1_id'] = 5
  Party.change_equipment('a', 'weapon', 'klinge')
  ids = Battle.animations_ids(Battle.actors[0])
  Database.database['weapons'].first.delete('animation1_id')
  ids == [5, 0]
end
check('Animationsdefinition wird aus der Datenbank gelesen') do
  reset
  Battle.animation_def(2)['name'] == 'Feuer' && Battle.animation_def(0).nil?
end
check('ID 0 löst keine Animation aus') do
  reset
  Battle.animation_an(Battle.actors[0], 0).nil?
end
check('Helden haben eine Position hinter der Kamera') do
  reset
  pos = Battle.kaempfer_position(Battle.actors[0])
  pos.is_a?(Array) && pos.size == 3
end
check('Gegner stehen vor dem Spieler') do
  reset
  gegner_pos = Battle.kaempfer_position(Battle.enemies[0])
  held_pos = Battle.kaempfer_position(Battle.actors[0])
  gegner_pos[2] > held_pos[2]
end

puts '== B5: Editor-Ausrüstung, Klassen und Kampfposition =='
# F9 legt Waffen mit kind = sword/axe/… an und Rüstungen mit slot. Die Engine
# darf daran nicht mehr scheitern.
Database.database['weapons'] << { 'id' => 'schwert', 'name' => 'Schwert', 'kind' => 'sword',
                                  'atk' => 20, 'spi' => 4, 'agi' => 2,
                                  'element_set' => ['feuer'] }
Database.database['armors'] << { 'id' => 'platte', 'name' => 'Platte', 'slot' => 'body',
                                 'def' => 9, 'spi' => 2 }
Database.database['armors'] << { 'id' => 'reif', 'name' => 'Reif', 'slot' => 'accessory',
                                 'agi' => 3 }
check('Editor-Waffe (kind sword) erhöht atk und bringt ihr Element') do
  reset
  Party.change_equipment('a', 'weapon', 'schwert') == :ok &&
    Battle.actors[0].atk > 10 && Battle.elemente_von(Battle.actors[0]) == ['feuer']
end
check('Editor-Rüstung (slot body) erhöht def und spi') do
  reset
  ohne_def = Battle.actors[0].def
  ohne_spi = Battle.actors[0].spi
  Party.change_equipment('a', 'armor', 'platte') == :ok &&
    Battle.actors[0].def > ohne_def && Battle.actors[0].spi > ohne_spi
end
check('Editor-Rüstung mit slot accessory passt nur auf accessory') do
  reset
  Party.change_equipment('a', 'armor', 'reif') == :slot_passt_nicht &&
    Party.change_equipment('a', 'accessory', 'reif') == :ok
end
check('Klasse verbietet eine nicht gelistete Waffe auch im Kampf') do
  reset
  Database.database['classes'].clear
  Database.database['classes'] << { 'id' => 'krieger', 'name' => 'Krieger',
                                    'weapons' => ['klinge'], 'armors' => [] }
  Party.held('a').class_id = 'krieger'
  ergebnis = Party.change_equipment('a', 'weapon', 'schwert')
  Database.database['classes'].clear
  ergebnis == :klasse_verboten && Party.held('a').equipment['weapon'].nil?
end
check('Klasse erlaubt die gelistete Waffe') do
  reset
  Database.database['classes'].clear
  Database.database['classes'] << { 'id' => 'krieger', 'name' => 'Krieger',
                                    'weapons' => ['schwert'] }
  Party.held('a').class_id = 'krieger'
  ergebnis = Party.change_equipment('a', 'weapon', 'schwert')
  Database.database['classes'].clear
  ergebnis == :ok
end

# Ein Gegner mit genug atk, damit die Dämpfung sichtbar wird (atk 1 der
# Attrappen-Gegner würde ohnehin auf den Mindestschaden 1 geklemmt).
def stark
  Battle::Battler.new(id: 'stark', name: 'Stark', hp: 500, atk: 100, def_: 0, agi: 1,
                      actor: false, defi: { 'id' => 'stark', 'atk' => 100 })
end
check('Kampfposition back federt körperliche Treffer ab') do
  reset
  Database.database['classes'].clear
  Database.database['classes'] << { 'id' => 'schuetze', 'name' => 'Schütze',
                                    'position' => 'back' }
  held = Battle.actors[0]
  mit_wurf(0.5) { Battle.angriff(stark, held, gegner: true) }
  vorn = 200 - held.hp
  held.hp = 200
  held.clear_guard!
  Party.held('a').class_id = 'schuetze'
  mit_wurf(0.5) { Battle.angriff(stark, held, gegner: true) }
  hinten = 200 - held.hp
  Database.database['classes'].clear
  vorn.positive? && hinten == (vorn * 70 / 100.0).round && hinten < vorn
end
check('Kampfposition dämpft nur körperliche Fertigkeiten') do
  reset
  Database.database['classes'].clear
  Database.database['classes'] << { 'id' => 'schuetze', 'name' => 'Schütze',
                                    'position' => 'back' }
  held = Battle.actors[0]
  angreifer = stark
  # Hieb ist körperlich, Feuer nicht - gleicher Wurf, gleiches Ziel.
  mit_wurf(0.5) { Battle.wende_skill_an(angreifer, Battle.skill_def('hieb'), held) }
  hieb_vorn = 200 - held.hp
  held.hp = 200
  mit_wurf(0.5) { Battle.wende_skill_an(angreifer, Battle.skill_def('feuer'), held) }
  feuer_vorn = 200 - held.hp
  held.hp = 200
  Party.held('a').class_id = 'schuetze'
  mit_wurf(0.5) { Battle.wende_skill_an(angreifer, Battle.skill_def('hieb'), held) }
  hieb_hinten = 200 - held.hp
  held.hp = 200
  mit_wurf(0.5) { Battle.wende_skill_an(angreifer, Battle.skill_def('feuer'), held) }
  feuer_hinten = 200 - held.hp
  Database.database['classes'].clear
  hieb_vorn.positive? && feuer_vorn.positive? &&
    hieb_hinten == (hieb_vorn * 70 / 100.0).round && hieb_hinten < hieb_vorn &&
    feuer_hinten == feuer_vorn
end
check('ohne Klassenregister bleibt der Schaden unverändert') do
  reset
  Database.database['classes'].clear
  held = Battle.actors[0]
  mit_wurf(0.5) { Battle.angriff(stark, held, gegner: true) }
  (200 - held.hp) == (100 - held.def / 2.0).round
end

Battle.abort! if Battle.active?
puts($fail.zero? ? 'BATTLE-A6-TEST OK (0 Fehler)' : "BATTLE-A6-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
