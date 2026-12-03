#encoding: utf-8
# ============================================================================
#  Kopfloser Test für game/engine/enemy_ai.rb (A6: Gegner-Aktionstabelle).
#     ruby -I game/engine tools/enemy_ai_test.rb
#  Prüft Bedingungen (XP condition_type), Rangfenster und gewichtete Wahl.
# ============================================================================

$LOAD_PATH.unshift(File.expand_path('../game/engine', __dir__))
require 'enemy_ai'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError, ScriptError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

ANGRIFF = { 'kind' => 'basic', 'basic' => 'attack', 'rating' => 5 }.freeze
WACHE   = { 'kind' => 'basic', 'basic' => 'guard', 'rating' => 3 }.freeze
FLUCHT  = { 'kind' => 'basic', 'basic' => 'escape', 'rating' => 1 }.freeze
FEUER   = { 'kind' => 'skill', 'skill' => 'feuerball', 'rating' => 7 }.freeze

puts '== Normalisierung (XP-Zahlen und Namen) =='
check('kind 0/1/2 -> basic/skill/transform') do
  [0, 1, 2].map { |k| EnemyAI.art({ 'kind' => k }) } == %w[basic skill transform]
end
check('basic 0..3 -> attack/guard/escape/nothing') do
  (0..3).map { |k| EnemyAI.basic({ 'basic' => k }) } == %w[attack guard escape nothing]
end
check('Namen bleiben stehen') do
  EnemyAI.art(FEUER) == 'skill' && EnemyAI.basic(WACHE) == 'guard'
end
check('fehlender kind/basic gilt als Angriff') do
  EnemyAI.art({}) == 'basic' && EnemyAI.basic({}) == 'attack'
end
check('condition_type 0..4 werden gelesen') do
  (0..4).map { |k| EnemyAI.bedingung({ 'condition_type' => k }) } ==
    %w[always turn hp level switch]
end
check('rating-Default ist 5 (XP)') { EnemyAI.rating({}) == 5 }
check('rating wird auf 1..10 geklemmt') do
  EnemyAI.rating({ 'rating' => 0 }) == 1 && EnemyAI.rating({ 'rating' => 99 }) == 10
end
check('skill_id liest skill und skill_id') do
  EnemyAI.skill_id(FEUER) == 'feuerball' && EnemyAI.skill_id({ 'skill_id' => 3 }) == '3'
end

puts '== Bedingungen =='
check('always gilt immer') { EnemyAI.erfuellt?({ 'condition' => 'always' }, {}) }
check('turn: Runde 0 bei a=0/b=3 erfüllt') do
  EnemyAI.erfuellt?({ 'condition' => 'turn', 'param1' => 0, 'param2' => 3 }, turn: 0)
end
check('turn: Runde 3 bei a=0/b=3 erfüllt') do
  EnemyAI.erfuellt?({ 'condition' => 'turn', 'param1' => 0, 'param2' => 3 }, turn: 3)
end
check('turn: Runde 2 bei a=0/b=3 nicht erfüllt') do
  !EnemyAI.erfuellt?({ 'condition' => 'turn', 'param1' => 0, 'param2' => 3 }, turn: 2)
end
check('turn: vor der Startrunde nicht erfüllt') do
  !EnemyAI.erfuellt?({ 'condition' => 'turn', 'param1' => 4, 'param2' => 2 }, turn: 2)
end
check('turn: Wiederholung 0 wird zu 1 (kein Divisionsfehler)') do
  EnemyAI.erfuellt?({ 'condition' => 'turn', 'param1' => 0, 'param2' => 0 }, turn: 5)
end
check('hp: 40 liegt in 0..50') do
  EnemyAI.erfuellt?({ 'condition' => 'hp', 'param1' => 0, 'param2' => 50 }, hp_prozent: 40)
end
check('hp: 60 liegt nicht in 0..50') do
  !EnemyAI.erfuellt?({ 'condition' => 'hp', 'param1' => 0, 'param2' => 50 }, hp_prozent: 60)
end
check('hp: vertauschte Grenzen werden gedreht') do
  EnemyAI.erfuellt?({ 'condition' => 'hp', 'param1' => 50, 'param2' => 0 }, hp_prozent: 40)
end
check('level: Stufe 5 >= 3') do
  EnemyAI.erfuellt?({ 'condition' => 'level', 'param1' => 3 }, level: 5)
end
check('level: Stufe 2 < 3') do
  !EnemyAI.erfuellt?({ 'condition' => 'level', 'param1' => 3 }, level: 2)
end
check('switch fragt den Prüfer') do
  aktion = { 'condition' => 'switch', 'param1' => 7 }
  EnemyAI.erfuellt?(aktion, switch: ->(id) { id == 7 }) &&
    !EnemyAI.erfuellt?(aktion, switch: ->(_id) { false })
end
check('switch ohne Prüfer ist nicht erfüllt') do
  !EnemyAI.erfuellt?({ 'condition' => 'switch', 'param1' => 7 }, {})
end
check('state fragt den Prüfer (Rune3D-Erweiterung)') do
  EnemyAI.erfuellt?({ 'condition' => 'state', 'param1' => 'gift' }, state: ->(id) { id == 'gift' })
end
check('condition_param1/2 (XP-Schreibweise) werden gelesen') do
  EnemyAI.erfuellt?({ 'condition_type' => 2, 'condition_param1' => 0,
                      'condition_param2' => 30 }, hp_prozent: 20)
end
check('unbrauchbare Aktion ist nicht erfüllt') { !EnemyAI.erfuellt?(nil, {}) }

puts '== Wahl (XP: Rangfenster und Gewichtung) =='
KONTEXT = { turn: 0, hp_prozent: 100, level: 1 }.freeze
check('ohne Aktionen nil') { EnemyAI.waehle([], KONTEXT).nil? }
check('nur erfüllige Aktionen zählen') do
  aktionen = [ANGRIFF, FEUER.merge('condition' => 'hp', 'param1' => 0, 'param2' => 50)]
  EnemyAI.verfuegbare(aktionen, KONTEXT) == [ANGRIFF]
end
check('einzige Aktion wird gewählt') { EnemyAI.waehle([ANGRIFF], KONTEXT) == ANGRIFF }
check('höchster Rang gewinnt bei Wurf 0') do
  EnemyAI.waehle([ANGRIFF, FEUER], KONTEXT, wurf: 0.0) == FEUER
end
check('Rangfenster schließt zu schwache Aktionen aus') do
  # FEUER 7, FLUCHT 1 -> Fenster (4, 7] lässt FLUCHT nie zu.
  10.times.all? { |i| EnemyAI.waehle([FEUER, FLUCHT], KONTEXT, wurf: i / 10.0) == FEUER }
end
check('gewichtete Wahl über das Fenster') do
  # FEUER 7 und ANGRIFF 5 liegen beide im Fenster (7-3=4). Summe 12:
  # Wurf 0.0..0.58 -> FEUER, darüber ANGRIFF.
  EnemyAI.waehle([FEUER, ANGRIFF], KONTEXT, wurf: 0.0) == FEUER &&
    EnemyAI.waehle([FEUER, ANGRIFF], KONTEXT, wurf: 0.9) == ANGRIFF
end
check('Wurf 1.0 fällt nicht aus der Liste') do
  !EnemyAI.waehle([FEUER, ANGRIFF], KONTEXT, wurf: 1.0).nil?
end

puts '== Zielrichtung =='
check('Angriff geht auf Helden') { EnemyAI.auf_helden?(ANGRIFF, nil) }
check('Schaden-Fertigkeit geht auf Helden') do
  EnemyAI.auf_helden?(FEUER, { 'scope' => 'enemy' })
end
check('Heilung geht auf eigene Reihen') do
  !EnemyAI.auf_helden?(FEUER, { 'scope' => 'ally' })
end
check('Selbstbuff bleibt beim Gegner') do
  !EnemyAI.auf_helden?(FEUER, { 'scope' => 'self' })
end

puts($fail.zero? ? 'ENEMY-AI-TEST OK (0 Fehler)' : "ENEMY-AI-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
