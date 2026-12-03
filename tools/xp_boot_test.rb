#encoding: utf-8
# ============================================================================
#  Kopfloser Test für ROADMAP A8 / Schritt B-1: die XP-Game_*-Defaultscripts
#  (005-022) sind in den Engine-Prozess geladen und an das 3D-/GameState-
#  Backend gekoppelt (xp_boot.rb) - statt der RGSS::Game*-Wrapper.
#
#  Prüft:
#    - XPBoot.load! lädt die echten ::Game_*-Klassen (Top-Level).
#    - RGSS.setup besetzt $game_* mit den XP-Klassen.
#    - Reine Spiellogik läuft auf dem A1-Datenmodell: Game_Actor (Werte,
#      Skills, EXP-Aufstieg), Game_Enemy, Game_Troop#setup, Game_BattleAction.
#    - Karten-Adapter: RPG.map_from_json + load_data("Data/Map###.rxdata")
#      liefern ein RPG::Map; Game_Map#setup funktioniert.
#    - 3D-Brücken: $game_party (Party), $game_player (Rune::Player),
#      $game_map (Game), $game_screen (Weather) - inkl. XP-Integer-Index.
#
#  Kopflos: ruby -I game/engine tools/xp_boot_test.rb
# ============================================================================

module Rune
  ROOT = File.expand_path('..', __dir__)

  module Log
    def self.info(_m) = nil
    def self.warn(m) = puts("WARN  #{m}")
    def self.error(m) = puts("ERROR #{m}")
  end

  module Player
    @pos = [0.0, 0.0, 0.0]
    class << self
      attr_accessor :pos
    end
    def self.teleport(x, y, z) = (self.pos = [x, y, z])
    def self.position = pos
  end

  module Camera
    @yaw = 0.0
    class << self
      attr_accessor :yaw
    end
  end

  module Sound
    def self.play(*) = nil
    def self.loop(*) = nil
    def self.stop(*) = nil
  end

  module Input
    @pressed = []
    @down = []
    class << self
      attr_accessor :pressed, :down
    end
    def self.pressed?(key) = @pressed.include?(key)
    def self.down?(key) = @down.include?(key)
  end

  module Physics
    @solids = []
    class << self
      attr_accessor :solids
    end
    def self.solid_at?(x, y, z)
      @solids.any? { |b| x >= b[0] && x <= b[3] && y >= b[1] && y <= b[4] && z >= b[2] && z <= b[5] }
    end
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

# Game-Attrappe mit Karte, Events und Zufallskämpfen für den Adapter.
module Game
  @map = {
    'name' => 'Testkarte',
    'terrain' => { 'width' => 120.0, 'height' => 90.0 },
    'encounters' => { 'troops' => ['waldweg'], 'steps' => 25 },
    'events' => [{ 'id' => 7, 'name' => 'Wache', 'x' => 10.0, 'z' => 12.0, 'pages' => [] }]
  }
  @map_id = 'welt01'
  @events = []
  @npcs = []
  class << self
    attr_accessor :map, :map_id, :events, :npcs
  end
  def self.gy(_x, _z) = 0.0
  def self.set_sky(changes) = (@sky = changes)
  def self.sky = @sky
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
require 'xp_manifest'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError => e
  puts "  FAIL #{name} (Ausnahme: #{e.class}: #{e.message})"
  $fail += 1
end

FakeEvent = Struct.new(:id, :name, :x, :z)

puts '== B-1: XP-Game_*-Klassen geladen =='
RGSS.setup
check('XPBoot.loaded?') { XPBoot.loaded? }
check('echte ::Game_*-Klassen auf Top-Level') do
  %w[Game_Screen Game_Picture Game_Battler Game_BattleAction Game_Actor Game_Enemy
     Game_Actors Game_Party Game_Troop Game_Map Game_CommonEvent Game_Character
     Game_Event Game_Player].all? { |n| Object.const_defined?(n) }
end
check('Game_Actor < Game_Battler, Game_Player < Game_Character') do
  Game_Actor.ancestors.include?(Game_Battler) && Game_Player.ancestors.include?(Game_Character)
end
check('$game_* sind XP-Klassen (keine RGSS::Game*-Wrapper)') do
  $game_party.is_a?(Game_Party) && $game_player.is_a?(Game_Player) &&
    $game_map.is_a?(Game_Map) && $game_screen.is_a?(Game_Screen) &&
    $game_actors.is_a?(Game_Actors) && $game_troop.is_a?(Game_Troop)
end
check('Manifest: 005-022 sind definition-Stufe (ladbar)') do
  Rune::XPManifest.loadable.map(&:number).include?(5) &&
    Rune::XPManifest.loadable.map(&:number).include?(22)
end

puts '== Reine Spiellogik auf dem A1-Datenmodell =='
check('Game_Actor: Werte aus $data_actors/$data_classes') do
  a = Game_Actor.new(1)
  a.setup(1)
  a.name.is_a?(String) && !a.name.empty? && a.maxhp.positive? && a.maxsp >= 0 &&
    a.level >= 1 && a.skills.is_a?(Array)
end
check('Game_Actor: EXP-Aufstieg') do
  a = Game_Actor.new(1)
  a.setup(1)
  vorher = a.level
  a.exp += 100_000
  a.level > vorher
end
check('Game_Enemy: Werte aus $data_enemies') do
  e = Game_Enemy.new(1, 0)
  e.name.is_a?(String) && e.maxhp.positive?
end
check('Game_Troop#setup erzeugt Gegner') do
  t = Game_Troop.new
  t.setup(1)
  t.enemies.is_a?(Array) && !t.enemies.empty? && t.enemies.all? { |e| e.is_a?(Game_Enemy) }
end
check('Game_BattleAction: Grundzustand') do
  ba = Game_BattleAction.new
  ba.respond_to?(:kind) && ba.respond_to?(:basic)
end
check('Game_Party: setup_starting_members aus $data_system') do
  $game_party.actors.is_a?(Array)
end

puts '== Karten-Adapter: RPG.map_from_json + load_data =='
check('RPG::Map-Klasse vorhanden') { Object.const_defined?('RPG') && RPG.const_defined?(:Map) }
karte = RPG.map_from_json(Game.map, Database.database)
check('map_from_json: Typ + Masse') do
  karte.is_a?(RPG::Map) && karte.width == 120 && karte.height == 90
end
check('map_from_json: encounter_step aus JSON') { karte.encounter_step == 25 }
check('map_from_json: encounter_list als Truppen-Indizes') do
  karte.encounter_list.is_a?(Array) && karte.encounter_list.all? { |i| i.is_a?(Integer) }
end
check('map_from_json: Events als Hash {id => RPG::Event}') do
  karte.events.is_a?(Hash) && karte.events[7].is_a?(RPG::Event) && karte.events[7].name == 'Wache'
end
check('map_from_json: data ist Table (3 Ebenen)') do
  karte.data.is_a?(Table) && karte.data.xsize == 120 && karte.data.ysize == 90
end
check('load_data("Data/Map001.rxdata") -> RPG::Map') do
  load_data('Data/Map001.rxdata').is_a?(RPG::Map)
end
check('Game_Map#setup läuft über den Adapter') do
  m = Game_Map.new
  m.setup(1)
  m.instance_variable_get(:@map).is_a?(RPG::Map)
end

puts '== 3D-Brücken: Backend-Kopplung =='
check('$game_party.gold/gain_gold -> Party') do
  $game_party.gain_gold(50)
  $game_party.lose_gold(20)
  $game_party.gold == Party.gold && $game_party.gold == 30
end
check('$game_party.gain_item String-ID -> Party') do
  $game_party.gain_item('heiltrank', 2)
  $game_party.item_count('heiltrank') == 2 && $game_party.item_number('heiltrank') == 2
end
check('$game_party.gain_item XP-Integer-Index -> data_key') do
  idx = RGSS.data_id(:items, 'heiltrank')
  vorher = $game_party.item_count('heiltrank')
  $game_party.gain_item(idx, 1)
  $game_party.item_count('heiltrank') == vorher + 1
end
check('$game_party.actors.equal?(Party.actors)') { $game_party.actors.equal?(Party.actors) }
check('$game_player.moveto -> Rune::Player + Bodenhöhe') do
  $game_player.moveto(2.0, 3.0)
  Rune::Player.position == [2.0, 0.2, 3.0] && $game_player.x == 2.0 &&
    $game_player.y == 3.0 && $game_player.z == 3.0
end
check('$game_player.increase_steps zählt Party.steps') do
  vorher = $game_party.steps
  $game_player.increase_steps
  $game_party.steps == vorher + 1 && $game_player.steps.positive?
end
check('$game_player.make_encounter_count / decrease') do
  $game_player.make_encounter_count
  c = $game_player.encounter_count
  $game_player.decrease_encounter_count
  c.positive? && $game_player.encounter_count == c - 1
end
check('$game_map.width/height -> Game.map (3D-Terrain)') do
  $game_map.width == 120.0 && $game_map.height == 90.0 && $game_map.map_id == 'welt01'
end
check('$game_map.encounter_list/step -> Game.map') do
  $game_map.encounter_list == ['waldweg'] && $game_map.encounter_step == 25
end
check('S7: map_interpreter ist der Engine-Interpreter (nur einer)') do
  # XP Scene_Map#update fragt map_interpreter.running? - sähe es einen leeren
  # zweiten Interpreter, könnte es mitten in einem laufenden Event eine
  # Begegnung auslösen. Darum dasselbe Objekt, das Game.interpreter liefert.
  engine = Object.new
  Game.define_singleton_method(:interpreter) { engine }
  gleich = $game_system.map_interpreter.equal?(engine)
  Game.singleton_class.send(:remove_method, :interpreter)
  gleich && $game_system.map_interpreter.respond_to?(:update)
end
check('S8: neue Karte hat XP-Blank-Werte statt nil (Spriteset_Map)') do
  # XP::Spriteset_Map rechnet mit autotile_names[i], display_x/4, fog_zoom/100.
  # Ohne rxdata setzt die Brücke die XP-Blank-Werte bei der Erzeugung.
  m = Game_Map.new
  m.autotile_names.is_a?(Array) && m.autotile_names.size == 7 &&
    m.autotile_names.all? { |n| n.is_a?(String) } &&
    m.tileset_name == '' && m.data.is_a?(Table) && m.priorities.is_a?(Table) &&
    m.display_x.zero? && m.display_y.zero? && m.fog_zoom == 200 &&
    m.fog_opacity == 64 && m.fog_ox.zero? && m.fog_tone.is_a?(Tone) &&
    m.panorama_name == '' && m.fog_name == ''
end
check('S8: gesetzte Werte bleiben (Setup/Custom-Code überschreibt Blank)') do
  m = Game_Map.new
  m.autotile_names = ['a', 'b', 'c', 'd', 'e', 'f', 'g']
  m.tileset_name = 'eigenes_tileset'
  m.fog_zoom = 150
  m.autotile_names.first == 'a' && m.tileset_name == 'eigenes_tileset' && m.fog_zoom == 150
end
check('S8: Game_Map#update fährt einen Frame ohne rxdata (Scroll/Nebel)') do
  # XP Game_Map#update rechnet mit @scroll_rest > 0 und @fog_tone_duration.
  m = Game_Map.new
  m.update
  m.update
  true
end
check('S8: Spriteset_Map liest Wetter über $game_screen (Backend-Vertrag)') do
  Weather.set('regen', 2.0)
  typ = $game_screen.weather_type
  intensitaet = $game_screen.weather_intensity
  Weather.set('kein', 0.0)
  typ == 1 && intensitaet.to_f == 2.0 && $game_screen.weather_type.zero?
end
def xp_test_held
  Party::Actor.new(id: 'held_xp', name: 'Pruefheld', klass: 'Krieger', level: 1,
                   max_hp: 50, max_mp: 20, hp: 50, mp: 20,
                   atk: 10, def: 5, spi: 4, agi: 6, exp: 0)
end
check('S8: XP-Helden-API auf Party::Actor (Menüfenster)') do
  held = xp_test_held
  held.maxhp == 50 && held.sp == 20 && held.maxsp == 20 &&
    held.character_name == '' && held.character_hue.zero? &&
    held.battler_name == '' && held.class_name == 'Krieger' && held.exp_s == '0' &&
    held.weapon_id.zero? && held.armor1_id.zero? && held.dead? == false
end
check('S8: XP-Kampfwerte kommen aus Combat (eine Rechnung)') do
  require 'combat'
  require 'operands'
  held = xp_test_held
  werte = Combat.parameter(Operands.hash_von(held)) { |k, i| Party.equipment_def(k, i) }
  held.str == werte['str'].to_i && held.pdef == werte['pdef'].to_i &&
    held.eva == werte['eva'].to_i && held.mdef == werte['mdef'].to_i
end
check('S8: Zustände/Erholung über die XP-Namen, eine Quelle') do
  held = xp_test_held
  held.add_state('gift')
  hinzu = held.state?('gift')
  held.remove_state('gift')
  weg = !held.state?('gift')
  held.hp = 1
  tod = held.dead? == false
  held.recover_all
  hinzu && weg && tod && held.hp == 50 && held.mp == 20 && held.states.empty?
end
check('S8: XP-Grafik setzen und Ausrüstung platzieren') do
  # XP-Sicht: weapon_id/armorN_id sind Integer-Indizes in $data_weapons/
  # $data_armors (0 = leer). Der Platz hält weiter die Rune3D-String-ID -
  # eine Wahrheit, zwei Sichten. equip nimmt beide Formen.
  held = xp_test_held
  waffe = $data_weapons.compact.first
  ruestung = $data_armors.compact.first
  held.set_graphic('held_a', 0, 'kampf_a', 0)
  ok = held.character_name == 'held_a' && held.battler_name == 'kampf_a'
  ok &&= held.equip(0, waffe.id) && held.weapon_id == waffe.id &&
         held.equipment['weapon'] == RGSS.data_key(:weapons, waffe.id)
  # String-ID (Projekt-Code) landet auf demselben Platz.
  ok &&= held.equip(0, RGSS.data_key(:weapons, waffe.id)) && held.weapon_id == waffe.id
  # Rüstung landet auf dem Platz ihres kind (Schild/Helm/Körper/Accessoire).
  ok &&= held.equip(ruestung.kind + 1, ruestung.id) &&
         held.send("armor#{ruestung.kind + 1}_id") == ruestung.id
  ok && held.equip(0, 0) && held.weapon_id.zero? && held.equipment['weapon'].nil?
end
check('S8: XP-Vertrag - alle actor.-Namen der Defaultscripts sind vorhanden') do
  # Die XP-Menü-/Status-/Kampfszenen lesen $game_party.actors. Dieser Vertrag
  # verhindert, dass ein neuer XP-Aufruf wieder in NoMethodError läuft.
  held = xp_test_held
  namen = {}
  Dir[File.join(Rune::ROOT, 'XP-Defaultscript', '*.rb')].each do |f|
    File.read(f, encoding: 'utf-8').scan(/\b(?:actor|@actor)\.([a-z_][a-z_0-9]*[?=]?)/) do |treffer|
      namen[treffer[0]] ||= File.basename(f)
    end
  end
  fehlend = namen.keys.reject { |n| held.respond_to?(n) }.sort
  puts "       fehlend: #{fehlend.map { |n| "#{n} (#{namen[n]})" }.join(', ')}" unless fehlend.empty?
  !namen.empty? && fehlend.empty?
end
check('S8: eigene Felder von Party::Actor gewinnen (include, nicht prepend)') do
  held = xp_test_held
  held.hp = 7
  held.mp = 3
  # hp/mp/atk bleiben die Struct-Felder; die XP-Namen lesen dieselben Werte.
  held.hp == 7 && held.sp == 3 && held.maxhp == held.max_hp && held.atk == 10
end
check('S8: FigureSprite liefert die XP-Lese-API für 3D-Figuren') do
  figur = Class.new { include XPBoot::FigureSprite }.new
  figur.tile_id.zero? && figur.character_name == '' && figur.transparent &&
    figur.screen_z(8).zero? && figur.opacity == 255 && figur.animation_id.zero? &&
    figur.pattern.zero? && figur.direction == 2 && figur.bush_depth.zero?
end
check('S8: eigene Methoden einer Figur gewinnen gegen die Brücke') do
  eigene = Class.new do
    include XPBoot::FigureSprite
    def character_name = 'eigene_figur'
    def transparent = false
  end.new
  eigene.character_name == 'eigene_figur' && eigene.transparent == false && eigene.tile_id.zero?
end
check('S8: Blank-Werte überschreiben kein setup mit rxdata') do
  m = Game_Map.new
  m.setup(1)
  # setup hat @map/@tileset_name aus den Daten gesetzt - nicht die Blank-Werte.
  m.instance_variable_get(:@map).is_a?(RPG::Map) && m.data.is_a?(Table)
end
check('$game_map.event per ID und Name') do
  Game.events = [FakeEvent.new(7, 'Wache', 10.0, 12.0)]
  $game_map.event(7)&.name == 'Wache' && $game_map.event('Wache')&.id == 7
end
check('$game_screen.weather(1) -> Weather regen') do
  $game_screen.weather(1, 2.0)
  Weather.type == 'regen' && Weather.intensity == 2.0 && $game_screen.weather_type == 1
end
check('$game_screen.weather("none") -> kein') do
  $game_screen.weather('none')
  Weather.type == 'kein' && $game_screen.weather_type.zero?
end
check('$game_screen.start_tone_change -> Game.set_sky') do
  $game_screen.start_tone_change(Tone.new(10, 20, 30, 40), 0)
  Game.sky.is_a?(Hash) && Game.sky['tone'] == [10, 20, 30, 40]
end
check('$game_screen.update läuft (XP-Tone/Flash/Shake)') do
  $game_screen.start_flash(Color.new(255, 0, 0, 200), 4)
  $game_screen.update
  true
end

puts '== Quellen-Priorität + Fallback (scripts.json / XP-Defaultscript/) =='
require 'tmpdir'
require 'fileutils'

# Repo-Quelle: XP-Defaultscript/ liefert alle 18 Game_*-Skripte.
check('script_sources(Rune::ROOT) liefert 18 (Repo-Quelle)') do
  XPBoot.script_sources(Rune::ROOT).size == 18
end

# scripts.json hat Vorrang vor dem Verzeichnis (editierbar/gepackt).
tmp = Dir.mktmpdir('xp_boot_src')
begin
  eintraege = XPBoot::GAME_SCRIPTS.map do |n|
    datei = Dir[File.join(Rune::ROOT, 'XP-Defaultscript', format('%03d', n) + ' - *.rb')].first
    { 'name' => File.basename(datei, '.rb'), 'xp_default' => format('%03d', n),
      'autoload' => true, 'code' => File.read(datei, encoding: 'UTF-8') }
  end
  File.write(File.join(tmp, 'scripts.json'), JSON.generate('scripts' => eintraege), encoding: 'UTF-8')
  alter_root = $project_root
  $project_root = tmp
  check('scripts.json mit xp_default 005-022 hat Vorrang') do
    quellen = XPBoot.script_sources(File.join(tmp, 'kein_verzeichnis'))
    quellen.size == 18 && quellen.all? { |name, code| name.is_a?(String) && code.is_a?(String) }
  end

  # Leere Quelle: weder scripts.json noch Verzeichnis -> Fallback (Wrapper).
  leer = File.join(tmp, 'leer')
  FileUtils.mkdir_p(leer)
  File.write(File.join(leer, 'scripts.json'), JSON.generate('scripts' => []), encoding: 'UTF-8')
  $project_root = leer
  check('ohne Quelle: script_sources leer -> RGSS.setup nutzt Wrapper') do
    XPBoot.script_sources(File.join(leer, 'kein_verzeichnis')).empty?
  end
  $project_root = alter_root
ensure
  $project_root = nil
  FileUtils.rm_rf(tmp)
end

puts "XP-BOOT: #{$fail} Fehler"
exit($fail.zero? ? 0 : 1)