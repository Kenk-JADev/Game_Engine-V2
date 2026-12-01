#encoding: utf-8
# ============================================================================
#  Kopfloser Test für Speichern/Laden (Etappe 10): GameState-Snapshot,
#  Projekt-Spielstände, fired-Flags über JSON-Roundtrip.
#     ruby -I game/engine tools/save_test.rb
# ============================================================================

$LOAD_PATH.unshift(File.join(File.expand_path('..', __dir__), 'game', 'engine'))

module Rune
  ROOT = File.expand_path('..', __dir__)
  module Log
    def self.info(m) = nil
    def self.warn(m) = puts("WARN  #{m}")
    def self.error(m) = puts("ERROR #{m}")
  end
end

require 'state'
require 'issues'
require 'project'
require 'save_state'
require 'json'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
end

# --- GameState: Snapshot und Restore ---------------------------------------
GameState.reset!({ 'switches' => { 'a' => true, 'b' => false },
                   'variables' => { 'kristalle' => 2 } })
GameState.set_switch('b', true)
GameState.add_variable('kristalle', 1)

snap = GameState.snapshot
check('Snapshot enthält Schalter') { snap['switches'] == { 'a' => true, 'b' => true } }
check('Snapshot enthält Variablen') { snap['variables'] == { 'kristalle' => 3.0 } }

# JSON-Roundtrip (wie beim echten Speichern/Laden)
snap2 = JSON.parse(JSON.generate(snap))
GameState.reset!({ 'switches' => {}, 'variables' => {} })
GameState.restore!(snap2)
check('Restore nach Reset: Schalter') { GameState.switch('a') && GameState.switch('b') }
check('Restore nach Reset: Variable') { GameState.variable('kristalle') == 3.0 }

# Leerer Snapshot ist unschädlich
GameState.restore!({})
check('Leerer Snapshot: keine Schalter') { GameState.switch('a') == false }
check('Leerer Snapshot: Variable 0') { GameState.variable('kristalle') == 0.0 }

# --- Projekt-Spielstände ----------------------------------------------------
name = Project.create('SaveTest')
begin
  check('Neues Projekt ohne Spielstände') { Project.has_saves?(name) == false }
  check('latest_save nil') { Project.latest_save(name).nil? }
  check('load_save leerer Slot nil') { Project.load_save(name, 2).nil? }

  data1 = { 'map' => 'welt01', 'saved' => '2025-01-01 10:00', 'time' => 42.5,
            'player' => { 'x' => 1.5, 'y' => 0.2, 'z' => -3.0, 'yaw' => 3.14, 'mode' => 'third' },
            'state' => { 'switches' => { 'x' => true }, 'variables' => { 'kristalle' => 1.0 } },
            'party' => { 'actors' => [
              { 'id' => 'held1', 'name' => 'Aria', 'face_key' => 'held1_face' },
              { 'id' => 'held2', 'name' => 'Boro', 'face_key' => '' }
            ] },
            'fired' => ['Wegweiser am Zaun'] }
  Project.save(name, 1, data1)
  check('has_saves? nach Speichern') { Project.has_saves?(name) }

  d = Project.load_save(name, 1)
  check('Roundtrip: Karte') { d['map'] == 'welt01' }
  check('Roundtrip: Position') { d.dig('player', 'x') == 1.5 && d.dig('player', 'z') == -3.0 }
  check('Roundtrip: Blick') { d.dig('player', 'yaw') == 3.14 }
  check('Roundtrip: Schalter') { d.dig('state', 'switches', 'x') == true }
  check('Roundtrip: fired-Flags') { d['fired'] == ['Wegweiser am Zaun'] }

  check('save_info liefert Zeitstempel und Spielzeit') do
    info = Project.save_info(name, 1)
    info['saved'] == '2025-01-01 10:00' && info['time'] == 42.5
  end
  check('A9: save_info liefert die Gesichter der Heldengruppe') do
    faces = Project.save_info(name, 1)['faces']
    faces.is_a?(Array) && faces.size == 2 &&
      faces[0] == { 'name' => 'Aria', 'face_key' => 'held1_face' } &&
      faces[1]['face_key'] == ''
  end
  check('save_info leerer Slot nil') { Project.save_info(name, 3).nil? }

  Project.save(name, 3, { 'saved' => '2025-01-02 11:00' })
  check('latest_save = 3') { Project.latest_save(name) == 3 }
  Project.save(name, 2, { 'saved' => '2025-01-02 12:00' })
  check('latest_save bleibt 3') { Project.latest_save(name) == 3 }

  info = Project.info(name)
  check('info zählt Spielstände') { info['saves'] == 3 }
ensure
  Project.delete(name)
end
check('Testprojekt aufgeräumt') { !Project.valid?(name) }

# --- A9: SaveState (RGSS-Anteil) -------------------------------------------
# Leichtgewichtige Backend-Stubs: SaveState prüft nur defined?/respond_to?
# und delegiert. So ist der Vertrag ohne 3D-Backend kopflos prüfbar.
module ScreenFx
  @tone = nil
  class << self
    def tone_aktuell = @tone
    def reset = @tone = nil
    def tone(r:, g:, b:, gray:, frames: 0)
      @tone = { r: r, g: g, b: b, gray: gray }
    end
  end
end
module Weather
  @type = 'kein'
  @intensity = 0.0
  class << self
    attr_reader :type, :intensity
    def set(name, intensity = 1.0, _duration = 0.0)
      @type = name.to_s
      @intensity = intensity.to_f
    end
  end
end
module Pictures
  @bilder = {}
  class << self
    def alle = @bilder.transform_values(&:dup)
    def get(n) = @bilder[n]
    def reset = @bilder = {}
    def show(n, datei, x: 0, y: 0, zoom_x: 100, zoom_y: 100, opacity: 255, blend: 0, origin: 0)
      @bilder[n] = { datei: datei, x: x, y: y, zoom_x: zoom_x, zoom_y: zoom_y,
                     opacity: opacity, blend: blend, origin: origin,
                     angle: 0.0, drehung: 0.0, tone: { r: 0, g: 0, b: 0, gray: 0 } }
      true
    end
    def rotate(n, speed: 0) = @bilder[n] && (@bilder[n][:drehung] = speed)
    def tint(n, tone: {}, frames: 0) = @bilder[n] && (@bilder[n][:tone] = tone)
  end
end
class SaveStateSystemStub
  attr_accessor :message_position, :message_frame, :windowskin_name,
                :battle_bgm, :battle_end_me, :menu_bgm
  attr_reader :playing_bgm, :playing_bgs, :gespielt
  def initialize
    @message_position = 2
    @message_frame = 1
    @windowskin_name = 'Default'
    @battle_bgm = { 'name' => 'kampf', 'volume' => 90, 'pitch' => 100 }
    @battle_end_me = { 'name' => 'sieg', 'volume' => 100, 'pitch' => 100 }
    @menu_bgm = { 'name' => '', 'volume' => 100, 'pitch' => 100 }
    @playing_bgm = { 'name' => 'feld', 'volume' => 80, 'pitch' => 100 }
    @playing_bgs = nil
    @gespielt = []
  end
  def bgm_play(a) = @gespielt << [:bgm, a]
  def bgs_play(a) = @gespielt << [:bgs, a]
end

$game_system = SaveStateSystemStub.new
ScreenFx.tone(r: 40, g: -20, b: 0, gray: 10, frames: 0)
Weather.set('regen', 2.5)
Pictures.show(3, 'wolke.png', x: 12, y: 24, zoom_x: 150, zoom_y: 150,
              opacity: 200, blend: 2, origin: 1)
Pictures.rotate(3, speed: 30)
Pictures.tint(3, tone: { r: 20, g: 0, b: -10, gray: 0 }, frames: 0)
Pictures.get(3)[:angle] = 90.0

snap = SaveState.snapshot
check('A9: Snapshot sammelt game_system/screen/pictures') do
  snap.key?('game_system') && snap.key?('screen') && snap.key?('pictures')
end
check('A9: Snapshot ist JSON-fähig (String-Schlüssel)') do
  round = JSON.parse(JSON.generate(snap))
  round == snap
end

# Alles zurücksetzen und aus dem Roundtrip wiederherstellen.
$game_system = SaveStateSystemStub.new
$game_system.battle_bgm = { 'name' => '', 'volume' => 100, 'pitch' => 100 }
$game_system.playing_bgm.replace({ 'name' => '', 'volume' => 100, 'pitch' => 100 })
ScreenFx.tone(r: 0, g: 0, b: 0, gray: 0, frames: 0)
Weather.set('kein', 0)
Pictures.reset
SaveState.restore!(JSON.parse(JSON.generate(snap)))

check('A9: $game_system-Optionen und Kampf-Musik wiederhergestellt') do
  $game_system.message_position == 2 && $game_system.windowskin_name == 'Default' &&
    $game_system.battle_bgm['name'] == 'kampf' && $game_system.battle_end_me['name'] == 'sieg'
end
check('A9: laufende BGM wird beim Laden wieder abgespielt') do
  $game_system.gespielt.any? { |art, a| art == :bgm && a['name'] == 'feld' && a['volume'] == 80 }
end
check('A9: Bildschirmton wiederhergestellt') do
  ScreenFx.tone_aktuell == { r: 40, g: -20, b: 0, gray: 10 }
end
check('A9: Wetter wiederhergestellt') { Weather.type == 'regen' && Weather.intensity == 2.5 }
check('A9: Bild Lage/Zoom/Deckkraft/Blend/Ursprung wiederhergestellt') do
  b = Pictures.get(3)
  b && b[:datei] == 'wolke.png' && b[:x] == 12.0 && b[:zoom_x] == 150.0 &&
    b[:opacity] == 200 && b[:blend] == 2 && b[:origin] == 1
end
check('A9: Bild Drehung/Winkel/Tönung wiederhergestellt') do
  b = Pictures.get(3)
  b[:drehung] == 30.0 && b[:angle] == 90.0 && b[:tone][:r] == 20 && b[:tone][:b] == -10
end
check('A9: alter Spielstand ohne rgss ist ein Noop') { SaveState.restore!(nil) == false }
check('A9: leerer Snapshot liefert leeren Hash') do
  $game_system = nil
  ScreenFx.reset
  Weather.set('kein', 0)
  Pictures.reset
  SaveState.snapshot == {}
end

puts($fail.zero? ? 'SAVE-TEST OK (0 Fehler)' : "SAVE-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
