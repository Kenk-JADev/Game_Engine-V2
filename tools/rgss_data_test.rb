#encoding: utf-8
# ============================================================================
#  Kopfloser Test für das RGSS-Datenmodell (ROADMAP A1 / Stufe S3).
#
#  Prüft:
#    - Table/Color (RGSS-Werttypen, die das Datenmodell braucht)
#    - RPG::*-Datenklassen mit den kanonischen XP-Standardwerten
#    - den Adapter Rune3D-JSON -> XP-$data_* (Integer-Index, Index 0 = nil,
#      Feldübersetzung, Name<->Index-Brücke, verlustfreie Quelle)
#    - Zusammenspiel mit echten RGSS-Defaultscripts (Game_Battler/Game_Actor):
#      ein Held wird aus $data_* aufgebaut, lernt Fertigkeiten über die Klasse.
#
#  Läuft kopflos: ruby -I game/engine tools/rgss_data_test.rb
# ============================================================================

$LOAD_PATH.unshift(File.expand_path('../game/engine', __dir__))

module Rune
  ROOT = File.expand_path('..', __dir__)
  module Log
    def self.info(_m) = nil
    def self.warn(_m) = nil
    def self.error(_m) = nil
  end
end

require 'json'
require 'data'
require 'rgss_data'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError => e
  puts "  FAIL #{name} (Ausnahme: #{e.class}: #{e.message})"
  $fail += 1
end

puts '== Table (RGSS-Werttyp) =='
t = Table.new(6, 100)
check('Table: Größe 6x100, Start 0') { t.xsize == 6 && t.ysize == 100 && t[0, 1] == 0 }
check('Table: 2D setzen/lesen') { t[0, 1] = 500; t[2, 5] = 42; t[0, 1] == 500 && t[2, 5] == 42 }
check('Table: 1D-Zugriff') { u = Table.new(8); u[3] = 7; u[3] == 7 && u[0] == 0 }
check('Table: 3D-Zugriff') { v = Table.new(2, 2, 2); v[1, 1, 1] = 9; v[1, 1, 1] == 9 }
check('Table: außerhalb -> nil') { t[6, 0].nil? && t[-1, 0].nil? && t[0, 100].nil? }
check('Table: resize erhält Werte') do
  r = Table.new(3, 3); r[1, 1] = 5; r.resize(5, 5); r[1, 1] == 5 && r.xsize == 5 && r[4, 4] == 0
end

puts '== Color (RGSS-Werttyp) =='
check('Color: Standard + set') do
  c = Color.new(255, 128, 0, 255)
  c.red == 255 && c.green == 128 && c.blue == 0 && c.alpha == 255 &&
    c.set(1, 2, 3, 4).red == 1
end

puts '== RPG::*-Standardwerte (XP) =='
check('RPG::Actor: Parameter-Tabelle 6x100, Startwerte') do
  a = RPG::Actor.new
  a.parameters.is_a?(Table) && a.parameters[0, 1] == 500 && a.parameters[2, 1] == 50 &&
    a.initial_level == 1 && a.final_level == 99 && a.exp_basis == 30 && a.exp_inflation == 30
end
check('RPG::Skill: sp_cost/int_f/variance wie XP') do
  s = RPG::Skill.new
  s.sp_cost == 0 && s.int_f == 100 && s.mdef_f == 100 && s.variance == 15 && s.occasion == 1
end
check('RPG::Item: recover/consumable wie XP') do
  i = RPG::Item.new
  i.consumable == true && i.recover_hp == 0 && i.hit == 100 && i.menu_se.is_a?(RPG::AudioFile)
end
check('RPG::State: Raten 100, battle_only') do
  st = RPG::State.new
  st.maxhp_rate == 100 && st.atk_rate == 100 && st.battle_only == true && st.rating == 5
end
check('RPG::Enemy: actions + element_ranks') do
  e = RPG::Enemy.new
  e.actions.size == 1 && e.actions[0].is_a?(RPG::Enemy::Action) &&
    e.element_ranks.is_a?(Table) && e.maxhp == 500 && e.treasure_prob == 100
end
check('RPG::Troop: pages + member-Standard') do
  tr = RPG::Troop.new
  tr.pages.size == 1 && tr.pages[0].condition.is_a?(RPG::Troop::Page::Condition) &&
    RPG::Troop::Member.new.enemy_id == 1
end
check('RPG::Class: learnings + ranks') do
  k = RPG::Class.new
  k.learnings == [] && k.element_ranks.is_a?(Table) && k.state_ranks.is_a?(Table)
end
check('RPG::System: words + SE + party') do
  sys = RPG::System.new
  sys.words.is_a?(RPG::System::Words) && sys.words.gold == 'G' &&
    sys.decision_se.is_a?(RPG::AudioFile) && sys.party_members == [1] &&
    sys.switches[0].nil? && sys.test_troop_id == 1
end
check('RPG::AudioFile/MoveRoute/EventCommand') do
  RPG::AudioFile.new('x', 80).volume == 80 &&
    RPG::MoveRoute.new.list[0].is_a?(RPG::MoveCommand) &&
    RPG::EventCommand.new(101, 0, ['Text']).code == 101
end
check('RPG::Event::Page: condition/graphic verschachtelt') do
  pg = RPG::Event::Page.new
  pg.condition.self_switch_ch == 'A' && pg.graphic.direction == 2 && pg.trigger == 0
end

puts '== Adapter: Rune3D-JSON -> XP-$data_* =='
db = Database.database
sys = Database.system
ergebnis = RPG.from_database(db, sys)
d = ergebnis[:data]
idx = ergebnis[:index]

check('actors: Array, Index 0 = nil, RPG::Actor') do
  d[:actors].is_a?(Array) && d[:actors][0].nil? && d[:actors][1].is_a?(RPG::Actor) &&
    d[:actors][1].name == 'Arik' && d[:actors][2].name == 'Mira' && d[:actors].size == 3
end
check('actor: Parameter aus hp/mp/atk/def/agi/spi') do
  a = d[:actors][1]
  a.parameters[0, 1] == 120 && a.parameters[1, 1] == 15 && a.parameters[2, 1] == 14 &&
    a.parameters[5, 1] == 4 && a.parameters[0, 2] > 120
end
check('classes: fehlende Heldenklassen ergänzt (XP-Sicht)') do
  d[:classes][1].name == 'Vanguard' &&
    d[:classes].any? { |k| k && k.name == 'Krieger' } &&
    d[:classes].any? { |k| k && k.name == 'Magierin' }
end
check('actor.class_id zeigt auf die richtige Klasse') do
  d[:classes][d[:actors][1].class_id].name == 'Krieger' &&
    d[:classes][d[:actors][2].class_id].name == 'Magierin'
end
check('Klassen-Lernings aus Helden-Fertigkeiten') do
  krieger = d[:classes][d[:actors][1].class_id]
  krieger.learnings.map(&:skill_id).sort == [1, 2, 3] &&
    krieger.learnings.all? { |l| l.is_a?(RPG::Class::Learning) && l.level == 1 }
end
check('skills: sp_cost/scope/plus_state_set') do
  kraft = d[:skills][idx[:skills]['kraftschlag']]
  feuer = d[:skills][idx[:skills]['feuerball']]
  kraft.sp_cost == 5 && kraft.scope == 1 && kraft.power == 20 &&
    feuer.plus_state_set == [idx[:states]['brand']]
end
check('items: heal -> recover_hp, mana -> recover_sp') do
  heil = d[:items][idx[:items]['heiltrank']]
  mana = d[:items][idx[:items]['manatrank']]
  heil.recover_hp == 40 && heil.scope == 3 && mana.recover_sp == 20 &&
    heil.description.include?('40 HP')
end
check('weapons/armors: atk/pdef + Preis') do
  w = d[:weapons][1]; a = d[:armors][1]
  w.is_a?(RPG::Weapon) && w.atk == 12 && w.price == 180 &&
    a.is_a?(RPG::Armor) && a.pdef == 8 && a.price == 140
end
check('enemies: maxhp/str/int + Beute (item_id/treasure_prob)') do
  g = d[:enemies][idx[:enemies]['goblin']]
  g.maxhp == 35 && g.str == 9 && g.int == 3 &&
    g.item_id == idx[:items]['heiltrank'] && g.treasure_prob == 30 && g.exp == 12
end
check('troops: members mit enemy_id-Indizes') do
  wald = d[:troops][idx[:troops]['waldweg']]
  wald.members.map(&:enemy_id) == [idx[:enemies]['goblin'], idx[:enemies]['wolf']] &&
    wald.members.all? { |m| m.is_a?(RPG::Troop::Member) } && wald.pages.size == 1
end
check('states: poison -> slip_damage, hold_turn') do
  gift = d[:states][idx[:states]['gift']]
  gift.slip_damage == true && gift.hold_turn == 3 && gift.name == 'Gift'
end
check('animations/tilesets/common_events als XP-Arrays') do
  d[:animations][1].is_a?(RPG::Animation) && d[:tilesets][1].is_a?(RPG::Tileset) &&
    d[:common_events][1].is_a?(RPG::CommonEvent) && d[:common_events][1].trigger == 0
end
check('system: RPG::System, Startparty, words, SE, Schalter') do
  s = d[:system]
  s.is_a?(RPG::System) && s.party_members == [1, 2] && s.words.weapon == 'Waffe' &&
    s.decision_se.is_a?(RPG::AudioFile) && s.switches[0].nil? && s.switches.size == 5 &&
    s.variables.size == 2
end
check('Name<->Index-Brücke') do
  idx[:skills]['kraftschlag'] == 1 && idx[:items]['heiltrank'] == 1 &&
    idx[:enemies]['goblin'] == 1 && idx[:states]['gift'] == 1
end

puts '== Verlustfreiheit: Quelle bleibt unangetastet =='
check('Adapter verändert Database.database nicht') do
  vorher = JSON.generate(Database.database)
  RPG.from_database(Database.database, Database.system)
  JSON.generate(Database.database) == vorher
end
check('actors-Quellhash behält String-ID und Rune3D-Felder') do
  roh = Database.database['actors'][0]
  roh['id'] == 'arik' && roh['hp'] == 120 && roh['skills'].include?('kraftschlag')
end

puts '== Zusammenspiel mit echten RGSS-Defaultscripts =='
# Die Originalskripte (Game_Battler 1-3, Game_Actor, Game_Actors) werden isoliert
# geladen und bauen einen Helden ausschließlich aus den $data_*-Globalen auf.
$data_actors = d[:actors]
$data_classes = d[:classes]
$data_skills = d[:skills]
$data_states = d[:states]
$data_weapons = d[:weapons]
$data_armors = d[:armors]
$data_items = d[:items]
$data_enemies = d[:enemies]
$data_system = d[:system]
['007 - Game_Battler 1', '008 - Game_Battler 2', '009 - Game_Battler 3',
 '010 - Game_BattleAction', '011 - Game_Actor', '013 - Game_Actors'].each do |stamm|
  name = stamm + '.rb'
  eval(File.read(File.join(Rune::ROOT, 'XP-Defaultscript', name), encoding: 'UTF-8'),
       TOPLEVEL_BINDING, name)
end
$game_actors = Game_Actors.new
check('Game_Actors[1] baut Arik aus $data_*') do
  a = $game_actors[1]
  a.is_a?(Game_Actor) && a.name == 'Arik' && a.level == 1 && a.class_id == $data_actors[1].class_id
end
check('Game_Actor: maxhp/maxsp aus Parameter-Tabelle') do
  a = $game_actors[1]
  a.maxhp == 120 && a.maxsp == 15
end
check('Game_Actor: lernt Fertigkeiten über die Klasse') do
  a = $game_actors[1]
  a.skills.sort == [1, 2, 3] && a.skill_learn?(1) && !a.skill_learn?(4)
end
check('Game_Actor: base_str/base_int aus Tabelle') do
  a = $game_actors[1]
  a.base_str == 14 && a.base_int == 4
end
check('Game_Actor[2]: Mira kennt ihre Magie') do
  m = $game_actors[2]
  m.name == 'Mira' && m.maxhp == 80 && m.skills.include?(idx[:skills]['feuerball'])
end

puts
puts($fail.zero? ? 'RGSS-DATA-TEST OK (0 Fehler)' : "RGSS-DATA-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
