#encoding: utf-8
# ============================================================================
#  A5: eigenständige Menü-Szenen (Scene_Selectable/Item/Skill/Status/Equip/
#  Menu) mit nativen Attrappen. Kein D3D-/Fenstertest.
#     ruby -I game/engine tools/scenes_test.rb
# ============================================================================

module Rune
  module Log
    def self.info(_m); end
    def self.warn(_m); end
  end
  module Input
    @pressed = []
    @capture = true
    class << self
      attr_accessor :pressed, :capture
    end
    def self.pressed?(key) = @pressed.include?(key)
  end
  module Sound
    def self.play(*_a); end
  end
  module Simulation
    @paused = false
    class << self
      attr_accessor :paused
    end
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
  @texte = []
  class << self
    attr_reader :texte
  end
  def self.panel(*_a); end
  def self.text(_x, _y, wert, *_a) = @texte << wert.to_s
  def self.abdunkeln(*_a); end
end

module Game
  def self.gy(*_a) = 0.0
end
module Issues
  def self.report(*_a); end
end
module Graphics
  def self.update; end
end

module Database
  DB = {
    'gold' => 250,
    'actors' => [
      { 'id' => 'a', 'name' => 'Anna', 'class' => 'Kriegerin', 'level' => 1,
        'hp' => 100, 'mp' => 30, 'atk' => 12, 'def' => 9, 'spi' => 8, 'agi' => 8,
        'skills' => %w[heilung kraftschlag wut] },
      { 'id' => 'b', 'name' => 'Bela', 'class' => 'Magierin', 'level' => 1,
        'hp' => 80, 'mp' => 40, 'atk' => 8, 'def' => 6, 'spi' => 14, 'agi' => 10,
        'skills' => %w[heilung] }
    ],
    'items' => [
      { 'id' => 'heal', 'name' => 'Heiltrank', 'kind' => 'heal', 'power' => 40, 'start' => 3 },
      { 'id' => 'mana', 'name' => 'Manatrank', 'kind' => 'mana', 'power' => 15, 'start' => 1 },
      { 'id' => 'quest', 'name' => 'Brief', 'kind' => 'quest', 'start' => 1 }
    ],
    'weapons' => [
      { 'id' => 'klinge', 'name' => 'Klinge', 'kind' => 'weapon', 'atk' => 12, 'start' => 1 },
      { 'id' => 'axt', 'name' => 'Axt', 'kind' => 'weapon', 'atk' => 18, 'start' => 1 }
    ],
    'armors' => [
      { 'id' => 'mantel', 'name' => 'Mantel', 'kind' => 'armor', 'def' => 6, 'eva' => 3,
        'start' => 1 }
    ],
    'skills' => [
      { 'id' => 'heilung', 'name' => 'Heilung', 'kind' => 'heal', 'scope' => 'ally',
        'mp' => 5, 'power' => 40 },
      { 'id' => 'kraftschlag', 'name' => 'Kraftschlag', 'kind' => 'damage',
        'scope' => 'enemy', 'mp' => 5, 'power' => 20 },
      { 'id' => 'wut', 'name' => 'Wut', 'kind' => 'buff', 'scope' => 'self', 'mp' => 3,
        'state' => 'raserei', 'turns' => 3 },
      { 'id' => 'nurkampf', 'name' => 'NurKampf', 'kind' => 'heal', 'scope' => 'ally',
        'mp' => 1, 'power' => 10, 'occasion' => 3 }
    ],
    'states' => [
      { 'id' => 'raserei', 'name' => 'Raserei', 'kind' => 'atk_up', 'power' => 5, 'turns' => 3 }
    ],
    'enemies' => [{ 'id' => 'z', 'name' => 'Z', 'hp' => 30, 'atk' => 1, 'def' => 0, 'agi' => 1 }],
    'troops' => [{ 'id' => 'eins', 'name' => 'Eins', 'enemies' => %w[z] }]
  }.freeze
  def self.database = DB
end

class TestTemp
  attr_accessor :in_battle, :gameover
  def initialize
    @in_battle = false
    @gameover = false
  end
end
$game_temp = TestTemp.new

$LOAD_PATH.unshift(File.expand_path('../game/engine', __dir__))
require 'party'
require 'battle'
require 'scene_base'
require 'scene_selectable'
require 'scene_item'
require 'scene_skill'
require 'scene_status'
require 'scene_equip'
require 'scene_menu'

$scene = nil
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
  Party.setup(Database.database)
  Rune::Input.pressed = []
  Rune::Simulation.paused = false
  UI.texte.clear
  $scene = nil
  Scene_Menu.menu_index = 0
end

def druck(szene, *tasten)
  Rune::Input.pressed = tasten
  szene.update
ensure
  Rune::Input.pressed = []
end

puts '== Scene_Selectable: Listenführung und Welt =='
check('Szene hält die Welt an und gibt den Zeiger frei') do
  reset
  s = Scene_Item.new
  Rune::Simulation.paused && Rune::Input.capture == false
end
check('Cursor läuft mit Umbruch') do
  reset
  s = Scene_Item.new
  druck(s, :down)
  weiter = s.index == 1
  druck(s, :up)
  zurueck = s.index.zero?
  druck(s, :up)
  weiter && zurueck && s.index == s.anzahl - 1
end
check('Verlassen stellt die Welt wieder her und setzt die Karte') do
  reset
  s = Scene_Item.new
  s.verlassen
  !Rune::Simulation.paused && Rune::Input.capture == true
end
check('Esc verlässt die Szene') do
  reset
  s = Scene_Item.new
  $scene = s
  druck(s, :escape)
  !$scene.equal?(s)
end

puts '== Scene_Item =='
check('nur benutzbare Gegenstände mit Bestand') do
  reset
  Scene_Item.new.item_ids == %w[heal mana]
end
check('Listentext zeigt Namen und Menge') do
  reset
  Scene_Item.new.listen_texte.first.include?('Heiltrank') &&
    Scene_Item.new.listen_texte.first.include?('x3')
end
check('Enter öffnet die Zielwahl') do
  reset
  s = Scene_Item.new
  druck(s, :enter)
  s.ebene == :ziel && s.index.zero?
end
check('Heiltrank heilt das gewählte Ziel und verbraucht eins') do
  reset
  Party.find('a').hp = 40
  s = Scene_Item.new
  druck(s, :enter)          # Heiltrank -> Zielwahl
  druck(s, :enter)          # Anna
  Party.find('a').hp > 40 && Party.item_count('heal') == 2
end
check('volles Ziel lehnt ab, ohne zu verbrauchen') do
  reset
  s = Scene_Item.new
  druck(s, :enter)
  druck(s, :enter)
  Party.item_count('heal') == 3 && !s.meldung.nil?
end
check('Esc geht von der Zielwahl zurück zur Liste') do
  reset
  s = Scene_Item.new
  druck(s, :enter)
  druck(s, :escape)
  s.ebene == :item
end
check('aufgebrauchter Gegenstand verschwindet aus der Liste') do
  reset
  Party.take_item('mana', 1)
  Scene_Item.new.item_ids == %w[heal]
end
check('draw läuft ohne Fehler') do
  reset
  Scene_Item.new.draw
  UI.texte.any? { |t| t.include?('Gegenstände') }
end

puts '== Scene_Skill =='
check('occasion 3 (nur Kampf) ist im Menü nicht nutzbar') do
  reset
  !Scene_Skill.menue_faehig?(Party.skill_def('nurkampf'))
end
check('Heilung und Buff sind menüfähig, Schaden nicht') do
  reset
  Scene_Skill.menue_faehig?(Party.skill_def('heilung')) &&
    Scene_Skill.menue_faehig?(Party.skill_def('wut')) &&
    !Scene_Skill.menue_faehig?(Party.skill_def('kraftschlag'))
end
check('occasion 2 (nur Menü) ist nutzbar') do
  Scene_Skill.menue_faehig?({ 'kind' => 'damage', 'occasion' => 2 })
end
check('Held -> Fertigkeit -> Ziel') do
  reset
  s = Scene_Skill.new
  druck(s, :enter)
  held_ebene = s.ebene == :skill
  druck(s, :enter)
  held_ebene && s.ebene == :ziel
end
check('Heilung im Menü kostet MP und heilt') do
  reset
  Party.find('b').hp = 30
  s = Scene_Skill.new
  druck(s, :enter)          # Anna
  druck(s, :enter)          # Heilung -> Zielwahl
  druck(s, :down)           # Bela
  mp0 = Party.find('a').mp
  druck(s, :enter)
  Party.find('b').hp > 30 && Party.find('a').mp == mp0 - 5
end
check('ohne MP wird abgelehnt') do
  reset
  Party.find('a').mp = 0
  s = Scene_Skill.new
  druck(s, :enter)          # Anna -> Fertigkeiten
  druck(s, :enter)          # Heilung wählen: MP fehlen
  s.meldung.to_s.include?('MP') && s.ebene == :skill
end
check('Selbstbuff wirkt ohne Zielwahl') do
  reset
  s = Scene_Skill.new
  druck(s, :enter)          # Anna
  druck(s, :down)           # Wut (Selbstbuff)
  druck(s, :enter)
  Party.find('a').state?('raserei')
end
check('Esc steigt eine Ebene zurück') do
  reset
  s = Scene_Skill.new
  druck(s, :enter)
  druck(s, :escape)
  s.ebene == :held
end

puts '== Scene_Status =='
check('Kampfwerte enthalten Ausrüstung') do
  reset
  s = Scene_Status.new
  ohne = s.kampfwerte(Party.find('a'))['atk']
  Party.change_equipment('a', 'weapon', 'klinge')
  s.kampfwerte(Party.find('a'))['atk'] > ohne
end
check('Ausweichen kommt aus der Rüstung') do
  reset
  s = Scene_Status.new
  Party.change_equipment('a', 'armor', 'mantel')
  s.kampfwerte(Party.find('a'))['eva'] == 3
end
check('EXP-Balken steht bei 0 am Anfang') do
  reset
  Scene_Status.new.exp_anteil(Party.find('a')).zero?
end
check('EXP-Text nennt die nächste Schwelle') do
  reset
  s = Scene_Status.new
  s.exp_text(Party.find('a')).include?(Party.exp_fuer(Party.find('a'), 2).to_s)
end
check('Links/Rechts blättert durch die Helden') do
  reset
  s = Scene_Status.new
  druck(s, :right)
  weiter = s.index == 1
  druck(s, :left)
  weiter && s.index.zero?
end
check('Ausrüstung wird benannt') do
  reset
  Party.change_equipment('a', 'weapon', 'klinge')
  Scene_Status.new.ausruestung_texte(Party.find('a')).any? { |t| t.include?('Klinge') }
end
check('draw zeigt Werte und EXP') do
  reset
  Scene_Status.new.draw
  UI.texte.any? { |t| t.include?('ATK') } && UI.texte.any? { |t| t.include?('EXP') }
end

puts '== Scene_Equip =='
check('Bestand enthält beide Waffen') do
  reset
  s = Scene_Equip.new
  s.stuecke(Party.find('a'), 'weapon').map { |h| h['id'] } == %w[klinge axt]
end
check('Held -> Slot -> Stück -> angelegt') do
  reset
  s = Scene_Equip.new
  druck(s, :enter)          # Anna
  druck(s, :enter)          # Waffe
  druck(s, :enter)          # Klinge
  Party.find('a').equipment['weapon'] == 'klinge'
end
check('angelegtes Stück zählt mit include_equipment mit') do
  reset
  lager = Party.equipment_count('weapons', 'klinge')
  Party.change_equipment('a', 'weapon', 'klinge')
  Party.equipment_count('weapons', 'klinge') == lager &&
    Party.equipment_count('weapons', 'klinge', include_equipment: true) == lager + 1
end
check('dasselbe Stück noch einmal wählen legt es ab') do
  reset
  Party.change_equipment('a', 'weapon', 'klinge')
  s = Scene_Equip.new
  druck(s, :enter)          # Anna
  druck(s, :enter)          # Waffe
  # Klinge steht weiter in der Liste (include_equipment), Index finden.
  idx = s.stuecke(Party.find('a'), 'weapon').index { |h| h['id'] == 'klinge' }
  idx.times { druck(s, :down) }
  druck(s, :enter)
  Party.find('a').equipment['weapon'].to_s.empty?
end
check('Esc steigt von Stück zu Slot zurück') do
  reset
  s = Scene_Equip.new
  druck(s, :enter)
  druck(s, :enter)
  druck(s, :escape)
  s.ebene == :slot
end
check('leerer Bestand lehnt ab') do
  reset
  Party.change_equipment_stock('armors', 'mantel', 1, operation: 'subtract')
  s = Scene_Equip.new
  druck(s, :enter)          # Anna
  druck(s, :down)
  druck(s, :down)           # Accessoire: nichts im Bestand
  druck(s, :enter)
  s.ebene == :slot && !s.meldung.nil?
end

puts '== Scene_Menu und @@menu_index =='
check('Menüpunkte in XP-Reihenfolge') do
  reset
  Scene_Menu.befehle.map { |b| b['label'] }.first(4) ==
    %w[Gegenstand Fertigkeit Ausrüstung Status]
end
check('Cursor wird gemerkt') do
  reset
  s = Scene_Menu.new
  druck(s, :down)
  druck(s, :down)
  Scene_Menu.menu_index == 2
end
check('neue Szene startet auf dem gemerkten Punkt') do
  reset
  Scene_Menu.menu_index = 3
  Scene_Menu.new.index == 3
end
check('Verlassen merkt den Cursor') do
  reset
  s = Scene_Menu.new
  druck(s, :down)
  s.verlassen
  Scene_Menu.menu_index == 1
end
check('Enter öffnet die gewählte Szene') do
  reset
  s = Scene_Menu.new
  $scene = s
  druck(s, :enter)
  $scene.is_a?(Scene_Item)
end
check('die Unterszene kehrt zum Menü zurück') do
  reset
  menu = Scene_Menu.new
  $scene = menu
  druck(menu, :enter)
  item = $scene
  druck(item, :escape)
  $scene.equal?(menu)
end
check('menu_index wird auf gültige Werte geklemmt') do
  Scene_Menu.menu_index = -5
  negativ = Scene_Menu.menu_index.zero?
  Scene_Menu.menu_index = 999
  negativ && Scene_Menu.menu_index == 31
end
check('draw zeigt Gold und Party') do
  reset
  Scene_Menu.new.draw
  UI.texte.any? { |t| t.include?('Gold') } && UI.texte.any? { |t| t.include?('Anna') }
end

puts($fail.zero? ? 'SCENES-TEST OK (0 Fehler)' : "SCENES-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
