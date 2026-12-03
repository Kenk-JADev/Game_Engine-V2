#encoding: utf-8
# ============================================================================
#  Kopfloser Test für den XP-Stufenaufstieg (D4, Runde 22).
#     ruby -I game/engine tools/level_up_test.rb
#  Prüft Kurve, Aufstieg, Überschuss, RGSS-Route (actor.exp = n), Deckel und
#  dass ein Spielstand beim Laden keine Stufen nachholt.
# ============================================================================

module Rune
  ROOT = File.expand_path('..', __dir__)

  module Log
    @lines = []
    class << self
      attr_reader :lines
    end
    def self.info(m) = @lines << m.to_s
    def self.warn(m) = @lines << m.to_s
    def self.error(m) = @lines << m.to_s
  end
end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
require 'party'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

DB = {
  'gold' => 10,
  'actors' => [
    { 'id' => 'arik', 'name' => 'Arik', 'class' => 'Krieger', 'level' => 1,
      'hp' => 120, 'mp' => 15, 'atk' => 14, 'def' => 10, 'spi' => 4, 'agi' => 8,
      'exp' => 0 },
  ],
}

Party.setup(DB)
arik = Party.find('arik')

puts '== XP-Kurve =='
check('Stufe 1 verlangt 0 Exp') { Party.exp_for_level(1).zero? }
check('Stufe 2 = 1 Exp, Stufe 3 = 7 Exp (XP-Formel 2.7)') do
  Party.exp_for_level(2) == 1 && Party.exp_for_level(3) == 7
end
check('Kurve wächst monoton bis zur Höchststufe') do
  (2..Party::MAX_LEVEL).all? { |i| Party.exp_for_level(i) > Party.exp_for_level(i - 1) }
end
check('unter Stufe 1 bleibt die Schwelle 0') { Party.exp_for_level(0).zero? }
check('oberhalb der Höchststufe wird nicht weiter gerechnet') do
  Party.exp_for_level(500) == Party.exp_for_level(Party::MAX_LEVEL)
end

puts '== Aufstieg =='
check('keine Erfahrung, keine Stufe') do
  Party.gain_exp(arik, 0).zero? && arik.level == 1
end
check('genug Erfahrung hebt eine Stufe und erhöht das HP-Maximum') do
  hp_vorher = arik.max_hp
  stufen = Party.gain_exp(arik, 1)
  stufen == 1 && arik.level == 2 && arik.max_hp > hp_vorher
end
check('Aufstieg heilt nicht (HP/MP bleiben stehen, wie XP)') do
  vorher = [arik.hp, arik.mp]
  Party.gain_exp(arik, Party.exp_for_level(arik.level + 1) - arik.exp)
  [arik.hp, arik.mp] == vorher
end
check('Angriffswerte wachsen beim Aufstieg mit') do
  vorher = [arik.atk, arik.def, arik.spi, arik.agi]
  Party.gain_exp(arik, Party.exp_for_level(arik.level + 1) - arik.exp)
  nachher = [arik.atk, arik.def, arik.spi, arik.agi]
  nachher.zip(vorher).all? { |n, v| n > v }
end
check('Überschuss hebt mehrere Stufen auf einmal') do
  vorher = arik.level
  stufen = Party.gain_exp(arik, 500)
  arik.level > vorher + 1 && stufen == arik.level - vorher
end
check('Gesamt-Erfahrung bleibt stehen (Rune3D-Modell)') { arik.exp > 500 }

puts '== RGSS-Route (actor.exp = n) =='
check('exp= hebt Stufen wie gain_exp') do
  vorher = arik.level
  arik.exp = arik.exp + 500
  arik.level > vorher
end
check('negative Erfahrung wird auf 0 begrenzt, Stufen bleiben') do
  stufe = arik.level
  arik.exp = -50
  arik.exp.zero? && arik.level == stufe
end
check('next_exp liefert die nächste Schwelle') do
  arik.next_exp == Party.exp_for_level(arik.level + 1)
end
check('Höchststufe ist bei 99 gedeckelt') do
  arik.exp = Party.exp_for_level(Party::MAX_LEVEL)
  arik.level == Party::MAX_LEVEL && Party.gain_exp(arik, 99_999).zero?
end

puts '== Spielstand =='
Party.setup(DB)
Party.restore!({ 'actors' => [{ 'id' => 'arik', 'level' => 5, 'hp' => 50,
                                'mp' => 5, 'exp' => 1000 }] })
check('Laden holt keine Stufen nach (Werte sind schon eingerechnet)') do
  a = Party.find('arik')
  a.level == 5 && a.exp == 1000 && a.hp == 50
end
check('Snapshot enthält Stufe und Gesamt-Erfahrung') do
  eintrag = Party.snapshot['actors'].first
  eintrag['level'] == 5 && eintrag['exp'] == 1000
end

Party.setup(DB)
hoch = Party.find('arik')
Party.gain_exp(hoch, Party.exp_for_level(4))
check('Snapshot enthält die gewachsenen Werte (max_hp/Angriff)') do
  eintrag = Party.snapshot['actors'].first
  hoch.level >= 4 && eintrag['max_hp'] == hoch.max_hp && eintrag['atk'] == hoch.atk &&
    eintrag['max_hp'] > 120 && eintrag['atk'] > 14
end
check('Rundlauf: aufgestiegener Held behält seine Werte') do
  vorher = Party.snapshot
  Party.setup(DB)                # wie Game.load_game: erst Datenbank
  Party.restore!(vorher)         # dann Spielstand
  Party.snapshot == vorher
end
check('alter Spielstand ohne gewachsene Werte bleibt ladbar') do
  Party.setup(DB)
  Party.restore!({ 'actors' => [{ 'id' => 'arik', 'level' => 3, 'hp' => 40,
                                  'mp' => 2, 'exp' => 7 }] })
  a = Party.find('arik')
  a.level == 3 && a.max_hp == 120 && a.atk == 14 && a.hp == 40
end

# ---------------------------------------------------------------- A6: Kurven
# XP führt die Parameterkurve in RPG::Actor#parameters (Table 6x100) und die
# Erfahrungsschwelle in exp_list. Ohne diese Angaben bleibt das prozentuale
# Wachstum oben gültig - das prüft der folgende Block mit eigener Datenbank.
puts '== A6: Parameterkurve und eigene EXP-Liste =='
module Database
  KURVEN_DB = {
    'actors' => [
      { 'id' => 'kurve', 'name' => 'Kurve', 'level' => 1,
        'hp' => 100, 'mp' => 20, 'atk' => 10, 'def' => 8, 'spi' => 5, 'agi' => 8,
        'exp_list' => [0, 10, 30, 70],
        'parameters' => {
          'max_hp' => [100, 120, 145], 'max_mp' => [20, 25, 31],
          'str' => [20, 24, 29], 'dex' => [16, 18, 21],
          'agi' => [8, 9, 11], 'int' => [10, 12, 15]
        } },
      { 'id' => 'direkt', 'name' => 'Direkt', 'level' => 1,
        'hp' => 100, 'mp' => 20, 'atk' => 10, 'def' => 8, 'spi' => 5, 'agi' => 8,
        'parameters' => [[100, 130], [20, 26], [20, 24], [16, 18], [8, 10], [10, 12]] },
      { 'id' => 'ohne', 'name' => 'Ohne', 'level' => 1,
        'hp' => 100, 'mp' => 20, 'atk' => 10, 'def' => 8, 'spi' => 5, 'agi' => 8 }
    ]
  }.freeze
  def self.database = KURVEN_DB
end

Party.setup(Database.database)
check('exp_list hat Vorrang vor der globalen Kurve') do
  k = Party.find('kurve')
  Party.exp_fuer(k, 2) == 10 && Party.exp_fuer(k, 3) == 30 && k.next_exp == 10
end
check('ohne exp_list gilt die globale Kurve') do
  Party.exp_fuer(Party.find('ohne'), 3) == Party.exp_for_level(3)
end
check('Stufe 1 der eigenen Liste ist 0') { Party.exp_fuer(Party.find('kurve'), 1).zero? }
check('oberhalb der Liste fällt sie auf die globale Kurve zurück') do
  Party.exp_fuer(Party.find('kurve'), 50) == Party.exp_for_level(50)
end
check('Aufstieg setzt die Kurvenwerte statt prozentual zu wachsen') do
  k = Party.find('kurve')
  Party.level_up!(k)
  k.level == 2 && k.max_hp == 120 && k.max_mp == 25
end
check('XP-Grundwerte werden abgebildet (str->atk, dex->def, int->spi, agi)') do
  k = Party.find('kurve')
  k.atk == 24 && k.def == 18 && k.spi == 12 && k.agi == 9
end
check('HP/MP bleiben stehen und werden geklemmt (XP)') do
  k = Party.find('kurve')
  k.hp == 100 && k.mp == 20
end
check('gain_exp steigt über die eigene Schwelle auf') do
  k = Party.find('kurve')
  Party.gain_exp(k, 30)
  k.level == 3 && k.max_hp == 145 && k.atk == 29
end
check('XP-Table-Form (6 Zeilen) wird gelesen') do
  d = Party.find('direkt')
  Party.level_up!(d)
  d.level == 2 && d.max_hp == 130 && d.max_mp == 26 && d.atk == 24
end
check('ohne Kurve bleibt das prozentuale Wachstum') do
  o = Party.find('ohne')
  Party.level_up!(o)
  o.level == 2 && o.max_hp == 108 && o.atk == 11
end
check('kurven_wert klemmt auf die letzte Stufe') do
  kurve = Party.parameter_kurve(Party.find('kurve'))
  Party.kurven_wert(kurve, 'max_hp', 99) == 145
end
check('parameter_kurve ohne Angaben ist nil') do
  Party.parameter_kurve(Party.find('ohne')).nil?
end

# --- XP-Lernliste der Klasse (Game_Actor#setup/level_up) --------------------
# Database-Attrappe: class_def/skill_def lesen Database.database. Die Lernliste
# steht in classes[].learnings ({level, skill_id}); skill_id darf ID oder Name.
module Database
  @db = {}
  class << self
    attr_accessor :db
    def database = @db
  end
end
LERN_DB = {
  'actors' => [
    { 'id' => 'magier', 'name' => 'Magier', 'class_id' => 'mage', 'level' => 1,
      'hp' => 80, 'mp' => 40, 'atk' => 6, 'def' => 5, 'spi' => 12, 'agi' => 7,
      'skills' => ['funke'] },
    { 'id' => 'kurvenmagier', 'name' => 'Kurvenmagier', 'class_id' => 'mage', 'level' => 1,
      'hp' => 80, 'mp' => 40, 'atk' => 6, 'def' => 5, 'spi' => 12, 'agi' => 7,
      'parameters' => { 'max_hp' => [80, 90, 100, 110, 120], 'max_mp' => [40, 45, 50, 55, 60],
                        'str' => [6, 7, 8, 9, 10], 'dex' => [5, 6, 7, 8, 9],
                        'int' => [12, 14, 16, 18, 20], 'agi' => [7, 8, 9, 10, 11] } },
    { 'id' => 'ohneklasse', 'name' => 'Ohne', 'level' => 1, 'hp' => 50, 'mp' => 0 },
  ],
  'classes' => [
    { 'id' => 'mage', 'name' => 'Mage', 'learnings' => [
      { 'level' => 1, 'skill_id' => 'funke' },
      { 'level' => 2, 'skill_id' => 'feuerball' },
      { 'level' => 3, 'skill_id' => 'Eislanze' },   # Name statt ID
      { 'level' => 5, 'skill_id' => 'meteor' },
    ] },
  ],
  'skills' => [
    { 'id' => 'funke', 'name' => 'Funke' },
    { 'id' => 'feuerball', 'name' => 'Feuerball' },
    { 'id' => 'eislanze', 'name' => 'Eislanze' },
    { 'id' => 'meteor', 'name' => 'Meteor' },
  ],
}
Database.db = LERN_DB
Party.setup(LERN_DB)
puts '== XP-Lernliste der Klasse =='
check('Setup lernt Klassen-Fertigkeiten bis zur Startstufe (Stufe 1)') do
  Party.skills('magier') == ['funke']
end
check('Aufstieg auf Stufe 2 lernt Feuerball') do
  Party.level_up!(Party.find('magier'))
  Party.skills('magier').include?('feuerball')
end
check('Aufstieg auf Stufe 3 lernt Eislanze (Name wird zur ID aufgelöst)') do
  Party.level_up!(Party.find('magier'))
  Party.skills('magier').include?('eislanze')
end
check('Stufe 4 hat keine Lernung - keine neue Fertigkeit') do
  vorher = Party.skills('magier').dup
  Party.level_up!(Party.find('magier'))
  Party.skills('magier') == vorher
end
check('Stufe 5 lernt Meteor') do
  Party.level_up!(Party.find('magier'))
  Party.skills('magier').include?('meteor')
end
check('Kurven-Aufstieg lernt ebenfalls (level_up_aus_kurve)') do
  Party.level_up!(Party.find('kurvenmagier'))
  Party.skills('kurvenmagier').include?('feuerball')
end
check('Held ohne Klasse lernt nichts') do
  Party.level_up!(Party.find('ohneklasse'))
  Party.skills('ohneklasse').empty?
end
check('Setup mit Startstufe 3 lernt alle Lernungen bis dahin') do
  tief = Marshal.load(Marshal.dump(LERN_DB))
  tief['actors'][0]['level'] = 3
  Database.db = tief
  Party.setup(tief)
  Party.skills('magier') == %w[funke feuerball eislanze]
end
check('keine doppelten Fertigkeiten (Startliste + Lernung)') do
  Party.skills('magier').uniq.size == Party.skills('magier').size
end

puts($fail.zero? ? '== LEVEL-UP-TEST: ALLES GRÜN ==' : "== #{$fail} FEHLER ==")
exit($fail.zero? ? 0 : 1)
