#encoding: utf-8
# ============================================================================
#  B5: das F9-Register "Animationen" wirkt im Spiel.
#     ruby -I game/engine tools/animations_test.rb
#
#  Prüft ohne Engine: die Lesart der F9-Felder (frames/duration/position/
#  color/se), die XP-Altdaten (frame_max, numerische position, AudioFile-Hash)
#  und das Ausspielen über Effects/Rune::Sound.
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

module Database
  DB = {
    'animations' => [
      { 'id' => 1, 'name' => 'Treffer', 'key' => 'animation/treffer', 'color' => 0xFF0000,
        'frames' => 4, 'duration' => 24, 'position' => 'top', 'se' => 'schlag' },
      { 'id' => 2, 'name' => 'Feuer', 'frames' => 6, 'duration' => 40, 'position' => 'screen' },
      { 'id' => 3, 'name' => 'Alt', 'frame_max' => 2, 'position' => 2,
        'se' => { 'name' => 'alt_se', 'volume' => 50 } },
      { 'id' => 4, 'name' => 'Leer', 'frames' => 0, 'duration' => 0, 'color' => 0 },
      'kaputt'
    ]
  }.freeze
  @aktuell = DB
  class << self
    attr_accessor :aktuell
    def database = @aktuell
  end
end

require 'animations'

puts '== Animation finden =='
check('Nummer, Name und Schlüssel treffen dieselbe Animation') do
  Animations.defi(1)['name'] == 'Treffer' &&
    Animations.defi('1')['name'] == 'Treffer' &&
    Animations.defi('TREFFER')['id'] == 1 &&
    Animations.defi('animation/treffer')['id'] == 1
end
check('unbekannt, leer und 0 ergeben keine Animation') do
  Animations.defi(99).nil? && Animations.defi('').nil? &&
    Animations.defi(nil).nil? && Animations.defi(0).nil? && Animations.defi('0').nil?
end
check('kaputte Einträge werden übersprungen') { Animations.defi('kaputt').nil? }
check('fehlendes Register ergibt eine leere Liste statt einer Exception') do
  Database.aktuell = {}
  ergebnis = Animations.liste.empty? && Animations.defi(1).nil? &&
             Animations.werte(Animations.defi(1))['count'] == 16
  Database.aktuell = Database::DB
  ergebnis
end
check('eine Datenbank ohne Liste ergibt keine Animation') do
  Database.aktuell = { 'animations' => 'kaputt' }
  ergebnis = Animations.liste.empty? && Animations.defi('Treffer').nil?
  Database.aktuell = Database::DB
  ergebnis
end

puts '== Position und Klang =='
check('F9-Positionen werden gelesen') do
  Animations.position({ 'position' => 'top' }) == 'top' &&
    Animations.position({ 'position' => ' BOTTOM ' }) == 'bottom' &&
    Animations.position({ 'position' => 'screen' }) == 'screen'
end
check('XP-Position 0..3 gilt wie top/middle/bottom/screen') do
  Animations.position({ 'position' => 0 }) == 'top' &&
    Animations.position({ 'position' => 1 }) == 'middle' &&
    Animations.position({ 'position' => 2 }) == 'bottom' &&
    Animations.position({ 'position' => 3 }) == 'screen' &&
    Animations.position({ 'position' => '2' }) == 'bottom'
end
check('unbekannte oder fehlende Position gilt als Mitte') do
  Animations.position({ 'position' => 'daneben' }) == 'middle' &&
    Animations.position({}) == 'middle' && Animations.position(nil) == 'middle'
end
check('SE als Name und als XP-AudioFile') do
  Animations.se({ 'se' => 'schlag' }) == ['schlag', 0.7] &&
    Animations.se({ 'se' => { 'name' => 'alt_se', 'volume' => 50 } }) == ['alt_se', 0.5]
end
check('leerer oder fehlender Klang bleibt stumm') do
  Animations.se({ 'se' => '' }).nil? && Animations.se({ 'se' => '  ' }).nil? &&
    Animations.se({ 'se' => { 'name' => '' } }).nil? && Animations.se({}).nil?
end

puts '== Beschreibung aus den F9-Feldern =='
check('ohne Eintrag gilt der bisherige Standard-Burst') do
  w = Animations.werte(nil)
  w['color'] == 0xFFE14A && w['count'] == 16 && (w['life'] - 0.6).abs < 1e-9 &&
    w['offset'].zero? && w['screen'] == false
end
check('frames steuern die Partikelzahl') do
  Animations.werte({ 'frames' => 6 })['count'] == 24 &&
    Animations.werte({ 'frames' => 1 })['count'] == 4 &&
    Animations.werte({ 'frames' => 100 })['count'] == 64
end
check('duration rechnet Frames in Sekunden (40 fps)') do
  (Animations.werte({ 'duration' => 40 })['life'] - 1.0).abs < 1e-9 &&
    (Animations.werte({ 'duration' => 4 })['life'] - 0.1).abs < 1e-9 &&
    Animations.werte({ 'duration' => 1000 })['life'] == 3.0
end
check('XP-frame_max zählt, frames hat Vorrang') do
  Animations.werte({ 'frame_max' => 2 })['count'] == 8 &&
    Animations.werte({ 'frames' => 5, 'frame_max' => 2 })['count'] == 20
end
check('ungültige Bilder/Dauer fallen auf das Minimum zurück') do
  w = Animations.werte({ 'frames' => 0, 'duration' => 0 })
  w['count'] == 4 && (w['life'] - 0.15).abs < 1e-9 &&
    (Animations.werte({ 'duration' => -5 })['life'] - 0.6).abs < 1e-9
end
check('Farbe 0 bleibt schwarz (kein stiller Standard)') do
  Animations.werte({ 'color' => 0 })['color'].zero?
end
check('Position versetzt die Höhe, screen wird größer') do
  oben = Animations.werte({ 'position' => 'top' })
  unten = Animations.werte({ 'position' => 'bottom' })
  schirm = Animations.werte({ 'position' => 'screen' })
  oben['offset'] == 0.6 && unten['offset'] == -0.7 &&
    schirm['screen'] && schirm['size'] > oben['size'] && schirm['speed'] > oben['speed']
end
check('die Beschreibung verändert den Eintrag nicht') do
  eintrag = { 'frames' => 4, 'position' => 'top' }.freeze
  Animations.werte(eintrag)['count'] == 16 && eintrag.size == 2
end

puts '== Textur (C13) =='
check('sheet wird gelesen und getrimmt') do
  Animations.sheet({ 'sheet' => ' funke ' }) == 'funke' &&
    Animations.sheet({ 'sheet' => 'feuer' }) == 'feuer'
end
check('XP animation_name gilt wie sheet, sheet hat Vorrang') do
  Animations.sheet({ 'animation_name' => 'alt' }) == 'alt' &&
    Animations.sheet({ 'sheet' => 'neu', 'animation_name' => 'alt' }) == 'neu'
end
check('leeres/fehlendes sheet ergibt keine Textur') do
  Animations.sheet({ 'sheet' => '' }).nil? && Animations.sheet({ 'sheet' => '  ' }).nil? &&
    Animations.sheet({}).nil? && Animations.sheet(nil).nil?
end
check('die Beschreibung trägt das sheet') do
  Animations.werte({ 'sheet' => 'feuer' })['sheet'] == 'feuer' &&
    Animations.werte({})['sheet'].nil?
end
check('mit Textur und ohne eigene Farbe gilt Weiss (echte Textur)') do
  Animations.werte({ 'sheet' => 'feuer' })['color'] == 0xFFFFFF
end
check('eine gepflegte Farbe tönt die Textur weiterhin') do
  Animations.werte({ 'sheet' => 'feuer', 'color' => 0xFF0000 })['color'] == 0xFF0000 &&
    Animations.werte({ 'sheet' => 'feuer', 'color' => 0 })['color'].zero?
end
check('ohne Textur bleibt die Standardfarbe') do
  Animations.werte({})['color'] == 0xFFE14A
end

puts '== Ausspielen =='
# Vor den Attrappen: ohne Effects/Sound darf nichts passieren außer der
# Beschreibung - die Engine startet die Module später.
check('ohne Effects und Sound bleibt der Aufruf harmlos') do
  Animations.spiele(1.0, 2.0, 3.0, Database::DB['animations'][0])['count'] == 16
end

module Effects
  LETZTER = {}
  def self.burst(x, y, z, **opts)
    LETZTER.replace({ x: x, y: y, z: z }.merge(opts))
  end
end
module Rune
  module Sound
    LETZTER = []
    def self.play(name, volume = 1.0) = LETZTER.replace([name, volume])
  end
  module Player
    def self.position = [5.0, 1.0, 7.0]
  end
end

check('Effekt übernimmt Farbe, Menge, Dauer und Höhe') do
  Animations.spiele(1.0, 2.0, 3.0, Animations.defi(1))
  e = Effects::LETZTER
  e[:x] == 1.0 && (e[:y] - 2.6).abs < 1e-9 && e[:z] == 3.0 &&
    e[:color] == 0xFF0000 && e[:count] == 16 && (e[:life] - 0.6).abs < 1e-9
end
check('Animation mit sheet reicht die Textur an Effects weiter') do
  Animations.spiele(0.0, 0.0, 0.0, { 'sheet' => 'feuer', 'frames' => 4 })
  Effects::LETZTER[:texture] == 'feuer' && Effects::LETZTER[:color] == 0xFFFFFF
end
check('XP animation_name wird als Textur weitergereicht') do
  Animations.spiele(0.0, 0.0, 0.0, { 'animation_name' => 'alt_tex', 'frames' => 2 })
  Effects::LETZTER[:texture] == 'alt_tex'
end
check('gepflegte Farbe tönt die Textur beim Ausspielen') do
  Animations.spiele(0.0, 0.0, 0.0, { 'sheet' => 'feuer', 'color' => 0xFF0000 })
  Effects::LETZTER[:texture] == 'feuer' && Effects::LETZTER[:color] == 0xFF0000
end
check('Animation ohne sheet bleibt farbig (texture nil)') do
  Animations.spiele(0.0, 0.0, 0.0, Animations.defi(1))
  Effects::LETZTER[:texture].nil?
end
check('Klang der Animation wird gespielt') { Rune::Sound::LETZTER == ['schlag', 0.7] }
check('XP-Klang mit Lautstärke wird gespielt') do
  Animations.spiele(0.0, 0.0, 0.0, Animations.defi(3))
  Rune::Sound::LETZTER == ['alt_se', 0.5] && Effects::LETZTER[:count] == 8
end
check('Bildschirm-Animation sitzt vor dem Spieler') do
  Animations.spiele(9.0, 9.0, 9.0, Animations.defi(2))
  e = Effects::LETZTER
  e[:x] == 5.0 && (e[:y] - 2.2).abs < 1e-9 && e[:z] == 7.0 && e[:count] == 24
end
check('Animation ohne Klang lässt den letzten Klang stehen') do
  Rune::Sound::LETZTER.replace(['vorher', 1.0])
  Animations.spiele(0.0, 0.0, 0.0, Animations.defi(4))
  Rune::Sound::LETZTER == ['vorher', 1.0]
end

puts($fail.zero? ? 'ANIMATIONS-TEST OK (0 Fehler)' : "ANIMATIONS-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
