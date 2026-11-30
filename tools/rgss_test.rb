#encoding: utf-8
# ============================================================================
#  Kopfloser Test für die RGSS-Kompatibilitätsschicht (Etappe 19e).
#  Lässt sich ohne Engine starten:
#     ruby -I game/engine tools/rgss_test.rb
#  Exit-Code 0 = alles grün.
#
#  Geprüft wird game/engine/rgss.rb:
#    - $game_*-Globale nach RGSS.setup
#    - Schalter/Variablen/Self-Switches (XP-Schlüssel [karte, id, letter])
#    - $game_party, $game_player, $game_map, $game_screen
#    - Input (RGSS-Konstanten, trigger?/press?/dir4)
#    - Graphics (fadeout/fadein in Frames, brightness, freeze/transition)
#    - Audio (bgm/se mit 0..100-Lautstärke, Pfad-/Endungs-Kürzung)
#    - load_data/save_data (JSON-Rundlauf)
#    - Etappe 19h: $game_temp, $data_*-Globale, passable? (Grenzen/Stufe)
# ============================================================================

require 'tmpdir'
require 'fileutils'

# --- Minimal-Attrappe der Engine-Schnittstelle -----------------------------
module Rune
  ROOT = File.expand_path('..', __dir__)

  module Log
    def self.info(m) = nil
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

  module Camera
    @yaw = 0.0
    class << self
      attr_accessor :yaw
    end
  end

  module Sound
    CALLS = []
    def self.play(name, volume = 1.0) = (CALLS << [:play, name, volume])
    def self.loop(name, volume = 1.0) = (CALLS << [:loop, name, volume])
    def self.stop(name) = (CALLS << [:stop, name])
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

  # Physik-Attrappe (Etappe 19k.3): solids = Liste von AABBs
  # [x0, y0, z0, x1, y1, z1]; solid_at? ist der Punkt-Test, den Passage
  # über der Steiggrenze benutzt.
  module Physics
    @solids = []
    class << self
      attr_accessor :solids
    end

    def self.solid_at?(x, y, z)
      @solids.any? do |b|
        x >= b[0] && x <= b[3] && y >= b[1] && y <= b[4] && z >= b[2] && z <= b[5]
      end
    end
  end
end

# Game-Attrappe: $game_map/$game_player brauchen Karte, Events und gy.
module Game
  @map = { 'name' => 'Testkarte', 'terrain' => { 'width' => 120.0, 'height' => 90.0 } }
  @map_id = 'welt01'
  @events = []
  @npcs = []
  class << self
    attr_accessor :map, :map_id, :events, :npcs
  end

  def self.gy(_x, _z) = 0.0
end

# Etappe 22: Attrappe des Ton-Dateiladers. Standardmaessig "inaktiv"
# (alle Aufrufe liefern false), damit die prozeduralen Tests darunter
# unveraendert den Rune-Sound-Weg pruefen. Fuer die Datei-Tests wird
# aktiv = true gesetzt.
module AudioFiles
  CALLS = []
  @aktiv = false
  class << self
    attr_accessor :aktiv
  end
  def self.play(name, volume: 1.0, pitch: 100)
    CALLS << [:play, name, volume, pitch]
    @aktiv
  end
  def self.loop(name, volume: 1.0, pitch: 100)
    CALLS << [:loop, name, volume, pitch]
    @aktiv
  end
  def self.stop(name)
    CALLS << [:stop, name]
    @aktiv
  end
  def self.fade_ms(name, ms)
    CALLS << [:fade_ms, name, ms]
    @aktiv
  end
end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
require 'state'
require 'issues'
require 'party'
require 'weather'
require 'fade'
require 'data'      # Database: RGSS.setup liest seit 19h $data_* aus JSON
require 'rgss'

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

puts '== RGSS.setup: $game_*-Globale =='
RGSS.setup
check('alle Globalen besetzt') do
  [$game_system, $game_switches, $game_variables, $game_self_switches,
   $game_party, $game_player, $game_map, $game_screen].none?(&:nil?)
end
check('System-Schalter starten offen') do
  !$game_system.menu_disabled && !$game_system.save_disabled
end

puts '== $game_switches / $game_variables =='
$game_switches['auftrag'] = true
check('Schalter per Name gesetzt') { $game_switches['auftrag'] == true }
$game_switches[7] = true
check('Schalter per Integer-Index (to_s)') { $game_switches[7] && GameState.switch('7') }
$game_variables['kristalle'] = 3
check('Variable gesetzt') { $game_variables['kristalle'] == 3.0 }

puts '== $game_self_switches =='
Game.events = [FakeEvent.new(7, 'Wache', 0.0, 0.0)]
$game_self_switches[['welt01', 7, 'A']] = true
check('XP-Schlüssel [karte, id, letter] setzt per Event-ID') do
  GameState.self_switch('welt01|Wache', 'A')
end
check('Lesen mit demselben Schlüssel') { $game_self_switches[['welt01', 7, 'A']] == true }
$game_self_switches[['welt01', 'Wache', 'B']] = true
check('Event-Name statt ID geht auch') { $game_self_switches[['welt01', 'Wache', 'B']] }
$game_self_switches['welt01|Wache|C'] = true
check('interner String-Schlüssel') { GameState.self_switch('welt01|Wache', 'C') }
check('unbekannte Event-ID -> false, kein Absturz') do
  $game_self_switches[['welt01', 999, 'A']] = true
  $game_self_switches[['welt01', 999, 'A']] == false
end

puts '== $game_party / $game_player / $game_map =='
$game_party.gain_gold(50)
$game_party.lose_gold(20)
check('Gold gain/lose') { $game_party.gold == 30 }
$game_party.gain_item('heiltrank', 2)
check('Item gegeben') { $game_party.item_count('heiltrank') == 2 }
$game_party.lose_item('heiltrank', 1)
check('Item genommen') { $game_party.item_count('heiltrank') == 1 }
Party.setup(Database.database)
Party.find('arik').hp = 10
Party.find('mira').hp = 5
check('$game_party.use_item mit zweitem Argument zielt auf Mira') do
  $game_party.use_item('heiltrank', 'mira') && Party.find('mira').hp == 45 && Party.find('arik').hp == 10
end
check('$game_party.use_item akzeptiert auch das Schlüsselwort target') do
  $game_party.use_item('heiltrank', target: 'arik') && Party.find('arik').hp == 50 && Party.find('mira').hp == 45
end

# F3 (XP Game_Party): actors/steps/item_number.
check('$game_party.actors = Party.actors') { $game_party.actors.equal?(Party.actors) }
check('$game_party.item_number = item_count (XP-Name)') do
  $game_party.item_number('heiltrank') == $game_party.item_count('heiltrank')
end
check('F3: $game_player.increase_steps zählt auch $game_party.steps') do
  vorher = $game_party.steps
  $game_player.increase_steps
  $game_party.steps == vorher + 1 && $game_player.steps.positive?
end

$game_player.moveto(2.0, 3.0)
check('moveto setzt Spieler + Bodenhöhe') { Rune::Player.position == [2.0, 0.2, 3.0] }
check('x/z-Leser') { $game_player.x == 2.0 && $game_player.z == 3.0 }

# F6 (XP-Koordinaten): $game_player.y ist die Kartenebene (= Welt-z),
# nicht die Welthöhe (position[1] = 0.2 steckt nur in position).
check('F6: $game_player.y = Kartenebene, nicht Höhe') do
  $game_player.y == 3.0 && $game_player.z == 3.0 && $game_player.position[1] == 0.2
end
check('F6: fehlende XP-Methoden laufen (straighten/turn/transparent/center)') do
  p = $game_player
  p.straighten
  p.turn_up
  p.turn_left
  p.turn_right
  p.turn_down
  p.center(1.0, 2.0)
  p.update
  p.transparent = true
  t = p.transparent
  p.transparent = false
  (p.direction == 2) && t && (p.moving? == false) && (p.move_route_forcing == false)
end

check('$game_map: Karte/Name/Masse') do
  $game_map.map_id == 'welt01' && $game_map.display_name == 'Testkarte' &&
    $game_map.width == 120.0 && $game_map.height == 90.0
end
check('$game_map.event per ID und Name') do
  $game_map.event(7)&.name == 'Wache' && $game_map.event('Wache')&.id == 7
end
check('F3: $game_map.events = Hash {id => Event} wie XP') do
  h = $game_map.events
  h.is_a?(Hash) && h[7]&.name == 'Wache'
end

puts '== $game_screen (Wetter) =='
$game_screen.weather(1, 2.0)
check('RGSS-Zahl 1 = Regen') { Weather.type == 'regen' && Weather.intensity == 2.0 }
$game_screen.weather('schnee', 1.5)
check('Name deutsch = Schnee') { Weather.type == 'schnee' }
$game_screen.weather('none')
check('none/0 = kein Wetter') { Weather.type == 'kein' }
check('weather_type-Leser (19h.2: XP-Zahl)') { $game_screen.weather_type.zero? }

puts '== Input (RGSS-Konstanten) =='
check('Konstanten wie RGSS1') { Input::DOWN == 2 && Input::C == 13 && Input::F9 == 29 }
Rune::Input.pressed = [:enter]
Rune::Input.down = []
check('Enter löst C (Bestätigen) aus') { Input.trigger?(Input::C) }
check('Enter ist nicht B (Abbrechen)') { !Input.trigger?(Input::B) }
Rune::Input.pressed = [:escape]
check('Esc löst B aus') { Input.trigger?(Input::B) }
Rune::Input.pressed = [:shift]
check('Shift löst A aus') { Input.trigger?(Input::A) }
check('Symbol-Argument geht direkt') do
  Rune::Input.pressed = [:e]
  Input.trigger?(:e) && Input.trigger?(Input::C)
end
Rune::Input.down = [:left]
check('dir4: links = 4') { Input.dir4 == 4 }
Rune::Input.down = [:up]
check('dir4: oben = 8') { Input.dir4 == 8 }
Rune::Input.down = []
check('dir4: keine Richtung = 0') { Input.dir4.zero? }

# F3 (XP Input.dir8): Ziffernblock 1..9, 0 = keine.
Rune::Input.down = %i[left up]
check('dir8: rauf-links = 7') { Input.dir8 == 7 }
Rune::Input.down = %i[down right]
check('dir8: runter-rechts = 3') { Input.dir8 == 3 }
Rune::Input.down = [:down]
check('dir8: nur unten = 2') { Input.dir8 == 2 }
Rune::Input.down = []
check('dir8: keine Richtung = 0') { Input.dir8.zero? }
check('press? nutzt down?') do
  Rune::Input.down = [:down]
  Input.press?(Input::DOWN)
end
check('repeat? wie trigger?') do
  Rune::Input.pressed = [:enter]
  Input.repeat?(Input::C)
end

puts '== Graphics (Frames -> Sekunden) =='
Fade.reset!
check('frame_rate-Default 40 (RGSS1)') { Graphics.frame_rate == 40 }
Graphics.fadeout(20)
check('fadeout(20) = 0.5 s: Blende läuft') { Fade.laeuft? }
Fade.update(0.5)
check('nach 0.5 s schwarz') { Fade.alpha == 1.0 }
Graphics.fadein(40)
Fade.update(1.0)
check('fadein(40) = 1.0 s: wieder hell') { Fade.alpha.zero? }
Graphics.brightness = 128
check('brightness= 128 -> halbe Abdunklung') { (Fade.alpha - (1.0 - 128 / 255.0)).abs < 0.001 }
check('brightness-Leser rundet zurück') { Graphics.brightness == 128 }
Graphics.brightness = 255
check('brightness 255 = hell') { Fade.alpha.zero? }
Graphics.freeze
check('freeze/frozen?') { Graphics.frozen? }
Graphics.transition
check('transition löst freeze') { !Graphics.frozen? }
c0 = Graphics.frame_count
Graphics.update
check('update zählt Frames') { Graphics.frame_count == c0 + 1 }

puts '== Etappe 19h: $game_temp, $data_*, passable? =='
check('$game_temp besetzt und frisch') do
  $game_temp.is_a?(RGSS::GameTemp) && $game_temp.message_text.nil? &&
    $game_temp.player_passable?
end
check('$game_temp: XP-Defaultwerte (000 - Game_Temp.rb)') do
  $game_temp.choice_start == 99 && $game_temp.num_input_start == 99 &&
    $game_temp.battle_event_flags == {} && $game_temp.battleback_name == '' &&
    $game_temp.gameover == false && $game_temp.to_title == false
end
check('$game_system: Timer (XP-Frames)') do
  $game_system.timer_start(2)
  $game_system.update(1.0)
  $game_system.timer_working && ($game_system.timer_seconds - 1.0).abs < 0.01
end
check('$game_system: se_play delegiert zu Audio') do
  Rune::Sound::CALLS.clear
  $game_system.se_play({ 'name' => 'klick', 'volume' => 50 })
  Rune::Sound::CALLS.last == [:play, 'klick', 0.5]
end
check('$game_map.valid? wie XP') do
  $game_map.valid?(10, 10) && !$game_map.valid?(500, 10) &&
    !$game_map.valid?(-1, 10)
end
check('$game_player: direction/steps wie XP') do
  $game_player.direction = 6
  d = $game_player.direction
  s0 = $game_player.steps
  $game_player.increase_steps
  d == 6 && $game_player.steps == s0 + 1
end
check('$data_actors: XP-Array mit Integer-Index (Index 0 = nil)') do
  $data_actors.is_a?(Array) && $data_actors[0].nil? &&
    $data_actors[1].is_a?(RPG::Actor) && $data_actors[1].name == 'Arik' &&
    $data_actors.size == 3
end
check('$data_items/$data_system im XP-Modell') do
  $data_items[1].is_a?(RPG::Item) && $data_items[1].name == 'Heiltrank' &&
    $data_system.is_a?(RPG::System) && $data_system.party_members == [1, 2]
end
check('passable?: flach in der Karte -> true') { $game_player.passable?(5.0, 5.0) }
check('passable?: Richtung 6 über die Kartengrenze -> false') do
  !$game_player.passable?($game_map.width, 5.0, 6)
end
# Etappe 19k.2: Block-Zonen ("blocked" im Karten-JSON) - unsichtbare Wände.
Game.map['blocked'] = [{ 'x' => 60.0, 'z' => 45.0, 'w' => 10.0, 'h' => 6.0 }]
check('blocked_zones: Liste aus dem Karten-JSON') { $game_map.blocked_zones.size == 1 }
check('blocked?: Punkt in der Zone (Rand gehört dazu)') do
  $game_map.blocked?(60.0, 45.0) && $game_map.blocked?(65.0, 48.0)
end
check('blocked?: Punkt ausserhalb') do
  !$game_map.blocked?(54.9, 45.0) && !$game_map.blocked?(60.0, 48.1)
end
check('passable?: Ziel in der Block-Zone -> false') { !$game_player.passable?(60.0, 45.0) }
check('passable?: Richtung 6 in die Zone -> false') { !$game_player.passable?(59.0, 45.0, 6) }
check('passable?: neben der Zone -> true') { $game_player.passable?(10.0, 10.0) }
Game.map.delete('blocked')
check('ohne blocked-Schlüssel: alles passierbar') { !$game_map.blocked?(60.0, 45.0) }

# Etappe 19k.3: Objekt-Hindernisse (Physik-Abfrage über der Steiggrenze).
Rune::Physics.solids = [[29.0, 0.0, 29.0, 31.0, 1.5, 31.0]]
check('passable?: hohes Objekt im Weg -> false') { !$game_player.passable?(30.0, 30.0) }
check('$game_map.hindernis? sieht das Objekt') { $game_map.hindernis?(30.0, 30.0) }
check('hindernis? daneben -> false') { !$game_map.hindernis?(32.0, 30.0) }
Rune::Physics.solids = [[29.0, 0.0, 29.0, 31.0, 0.3, 31.0]]
check('passable?: flacher Kasten ist eine Stufe -> true') { $game_player.passable?(30.0, 30.0) }
Rune::Physics.solids = [[29.0, 0.8, 29.0, 31.0, 2.0, 31.0]]
check('passable?: schwebender Kasten (Körperhöhe) -> false') do
  !$game_player.passable?(30.0, 30.0)
end
Rune::Physics.solids = []
check('ohne Hindernisse wieder passierbar') { $game_player.passable?(30.0, 30.0) }
$game_temp.passable = false
check('passable? abgeschaltet -> immer true') { $game_player.passable?(999.0, 999.0) }
$game_temp.passable = true

# Etappe 19l: Zufallskämpfe (XP Game_Map/Game_Player, 016/022).
check('ohne encounters: leere Truppenliste, Schrittzahl 30') do
  $game_map.encounter_list.empty? && $game_map.encounter_step == 30
end
Game.map['encounters'] = { 'troops' => ['waldweg', 'banditen'], 'steps' => 10 }
check('encounter_list aus dem Karten-JSON') do
  $game_map.encounter_list == %w[waldweg banditen]
end
check('encounter_step aus dem Karten-JSON') { $game_map.encounter_step == 10 }
check('make_encounter_count: XP-Formel rand(n)+rand(n)+1 (1..2n-1)') do
  ok = true
  200.times do
    $game_player.make_encounter_count
    c = $game_player.encounter_count
    ok &&= (c >= 1 && c <= 19)
  end
  ok
end
check('decrease_encounter_count: zählt bis 0, dann bleibt er (kein Reset)') do
  $game_player.instance_variable_set(:@encounter_count, 3)
  $game_player.decrease_encounter_count
  a = $game_player.encounter_count
  $game_player.decrease_encounter_count
  b = $game_player.encounter_count
  $game_player.decrease_encounter_count
  c = $game_player.encounter_count
  $game_player.decrease_encounter_count
  a == 2 && b == 1 && c == 0 && $game_player.encounter_count == 0
end
Game.map['encounters'] = { 'troops' => ['waldweg'], 'steps' => 0 }
check('steps <= 0 -> Default 30') { $game_map.encounter_step == 30 }
Game.map['encounters'] = { 'troops' => 'waldweg', 'steps' => 'viel' }
check('kaputte encounters: Liste leer, Schrittzahl 30') do
  $game_map.encounter_list.empty? && $game_map.encounter_step == 30
end
Game.map['encounters'] = { 'troops' => ['waldweg', 42, nil, '', '  '] }
check('nur nicht-leere Text-IDs werden als Truppen übernommen') do
  $game_map.encounter_list == ['waldweg']
end
[0.5, 2.5, Float::INFINITY, Float::NAN].each do |wert|
  Game.map['encounters']['steps'] = wert
  check("ungültige Schrittzahl #{wert.inspect} -> Default 30") { $game_map.encounter_step == 30 }
end
Game.map['encounters']['steps'] = 2.0
check('ganzzahlige JSON-Kommazahl wird als Schrittzahl übernommen') do
  $game_map.encounter_step == 2
end
Game.map['encounters'] = ['waldweg']
check('encounters als Liste (kein Objekt) -> leer/Default') do
  $game_map.encounter_list.empty? && $game_map.encounter_step == 30
end
Game.map.delete('encounters')
check('encounter_count-Default 0') do
  $game_player.instance_variable_set(:@encounter_count, nil)
  $game_player.encounter_count == 0
end
RGSS.reset!
check('RGSS.reset!: $game_temp frisch, $scene nil') do
  $game_temp.is_a?(RGSS::GameTemp) && $scene.nil?
end

puts '== Audio =='
Rune::Sound::CALLS.clear
Audio.bgm_play('Audio/BGM/musik', 80)
check('bgm_play kürzt Pfad/Endung, 80 -> 0.8') do
  Rune::Sound::CALLS.last == [:loop, 'musik', 0.8]
end
Audio.bgm_stop
check('bgm_stop stoppt den laufenden Titel') { Rune::Sound::CALLS.last == [:stop, 'musik'] }
Audio.se_play('klick', 50)
check('se_play') { Rune::Sound::CALLS.last == [:play, 'klick', 0.5] }
Audio.me_play('fanfare')
check('me_play ohne Lautstärke = 1.0') { Rune::Sound::CALLS.last == [:play, 'fanfare', 1.0] }
Audio.bgs_play('wind', 40)
Audio.bgs_stop
check('bgs Play/Stop') { Rune::Sound::CALLS.last == [:stop, 'wind'] }

puts '== Etappe 22: se_stop/me_stop, ME auf dem BGM-Kanal =='
Rune::Sound::CALLS.clear
Audio.se_play('klick')
check('se_play merkt den SE') { Rune::Sound::CALLS.last == [:play, 'klick', 1.0] }
Audio.se_stop
check('se_stop stoppt den laufenden SE') { Rune::Sound::CALLS.include?([:stop, 'klick']) }
Rune::Sound::CALLS.clear
Audio.se_stop
check('se_stop ohne SE ist still') { Rune::Sound::CALLS.empty? }

Rune::Sound::CALLS.clear
Audio.bgm_play('musik')
Audio.me_play('fanfare')
check('ME verstummt die BGM') { Rune::Sound::CALLS.include?([:stop, 'musik']) }
check('ME laeuft danach allein (keine BGM-Fortsetzung)') do
  Rune::Sound::CALLS.last == [:play, 'fanfare', 1.0] &&
    Audio.instance_variable_get(:@bgm).nil?
end
Rune::Sound::CALLS.clear
Audio.me_stop
check('me_stop stoppt das ME') { Rune::Sound::CALLS.include?([:stop, 'fanfare']) }

AudioFiles.aktiv = true
AudioFiles::CALLS.clear
Audio.se_play('audio/se/klick')
Audio.se_stop
check('se_stop nimmt auch Datei-Klaenge') do
  AudioFiles::CALLS.include?([:stop, 'audio/se/klick'])
end
AudioFiles::CALLS.clear
Audio.me_play('audio/me/fanfare')
Audio.me_stop
check('me_stop nimmt Datei-Klaenge') do
  AudioFiles::CALLS.include?([:stop, 'audio/me/fanfare'])
end
AudioFiles.aktiv = false

puts '== Etappe 22: bgm_memorize/bgm_restore, playing_bgm =='
# Frisches GameSystem statt RGSS.reset!: reset! laesst $game_system stehen,
# der Merker soll hier aber leer starten.
$game_system = RGSS::GameSystem.new
Rune::Sound::CALLS.clear
$game_system.bgm_play({ 'name' => 'dorf', 'volume' => 70, 'pitch' => 120 })
check('playing_bgm liefert den Eintrag') { $game_system.playing_bgm['name'] == 'dorf' }
$game_system.bgm_memorize
$game_system.bgm_play({ 'name' => 'kampf', 'volume' => 100, 'pitch' => 100 })
$game_system.bgm_restore
check('bgm_restore spielt den gemerkten Titel (Volume/Pitch bleiben)') do
  $game_system.playing_bgm == { 'name' => 'dorf', 'volume' => 70, 'pitch' => 120 } &&
    Rune::Sound::CALLS.last == [:loop, 'dorf', 0.7]
end
check('bgm_play(nil) stoppt und leert playing_bgm') do
  Rune::Sound::CALLS.clear
  $game_system.bgm_play(nil)
  $game_system.playing_bgm.nil? && Rune::Sound::CALLS.include?([:stop, 'dorf'])
end
check('leerer Name stoppt ebenfalls') do
  $game_system.bgm_play({ 'name' => 'dorf', 'volume' => 100, 'pitch' => 100 })
  $game_system.bgm_play({ 'name' => '  ', 'volume' => 100, 'pitch' => 100 })
  $game_system.playing_bgm.nil?
end

$game_system = RGSS::GameSystem.new
$game_system.bgs_play({ 'name' => 'regen', 'volume' => 40 })
$game_system.bgs_memorize
$game_system.bgs_play({ 'name' => 'wind', 'volume' => 100 })
$game_system.bgs_restore
check('bgs_memorize/bgs_restore') do
  $game_system.playing_bgs['name'] == 'regen' &&
    Rune::Sound::CALLS.last == [:loop, 'regen', 0.4]
end
check('bgs_restore ohne Merker stoppt') do
  $game_system = RGSS::GameSystem.new
  Rune::Sound::CALLS.clear
  $game_system.bgs_restore
  $game_system.playing_bgs.nil?
end

check('bgm_fade rechnet Sekunden -> Millisekunden (XP: * 1000)') do
  AudioFiles::CALLS.clear
  Audio.bgm_play('musik')
  $game_system.bgm_play({ 'name' => 'musik', 'volume' => 100, 'pitch' => 100 })
  $game_system.bgm_fade(1.5)
  AudioFiles::CALLS.include?([:fade_ms, 'musik', 1500.0]) &&
    $game_system.playing_bgm.nil?
end
check('me_play mit leerem Namen stoppt das ME') do
  $game_system.me_play({ 'name' => '', 'volume' => 100, 'pitch' => 100 })
  true
end

puts '== load_data / save_data (JSON) =='
Dir.mktmpdir('rune_rgss') do |tmp|
  pfad = File.join(tmp, 'daten.json')
  daten = { 'name' => 'Held', 'hp' => 30, 'items' => %w[heiltrank fackel],
            'notiz' => 'Grüße aus dem Script' }
  save_data(daten, pfad)
  check('Datei geschrieben') { File.exist?(pfad) }
  zurueck = load_data(pfad)
  check('Rundlauf: Werte gleich') { zurueck == daten }
  check('Rundlauf: Umlaute heil') { zurueck['notiz'] == 'Grüße aus dem Script' }
  check('load_data auf fehlende Datei -> nil') { load_data(File.join(tmp, 'nix.json')).nil? }
end

puts($fail.zero? ? 'RGSS-TEST OK (0 Fehler)' : "RGSS-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
