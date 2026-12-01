#encoding: utf-8
# ============================================================================
#  Kopfloser Test für game/engine/combat.rb (A6: XP-Kampfmathematik).
#     ruby -I game/engine tools/combat_test.rb
#  Prüft Element-/Zustandsränge, Treffer/Ausweichen, Streuung, die
#  Parameter-Ableitung mit Ausrüstung und die Zustands-Folgewirkungen.
# ============================================================================

$LOAD_PATH.unshift(File.expand_path('../game/engine', __dir__))
require 'combat'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError, ScriptError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

puts '== Element-Ränge (XP: element_ranks A..F) =='
check('A..F ergeben 200/150/100/50/0/-100') do
  %w[A B C D E F].map { |r| Combat::ELEMENT_RANKS[r] } == [200, 150, 100, 50, 0, -100]
end
check('fehlender Rang = neutral 100') { Combat.element_rate({}, 'feuer') == 100 }
check('Buchstaben-Rang wird gelesen') do
  Combat.element_rate({ 'element_ranks' => { 'feuer' => 'A' } }, 'feuer') == 200
end
check('Kleinbuchstabe und Leerraum toleriert') do
  Combat.element_rate({ 'element_ranks' => { 'feuer' => ' a ' } }, 'feuer') == 200
end
check('Prozentzahl wird direkt übernommen') do
  Combat.element_rate({ 'element_ranks' => { 'eis' => 50 } }, 'eis') == 50
end
check('XP-Table-Index 1..6 meint A..F') do
  Combat.element_rate({ 'element_ranks' => { 'eis' => 6 } }, 'eis') == -100
end
check('unbekanntes Element bleibt neutral') do
  Combat.element_rate({ 'element_ranks' => { 'feuer' => 'A' } }, 'eis') == 100
end
check('elements_rate nimmt den höchsten Satz (XP: elements_max_rate)') do
  ziel = { 'element_ranks' => { 'feuer' => 'D', 'eis' => 'A' } }
  Combat.elements_rate(ziel, %w[feuer eis]) == 200
end
check('leeres Element-Set = 100') { Combat.elements_rate({}, []) == 100 }
check('Element-Set darf nil/leer enthalten') do
  Combat.elements_rate({ 'element_ranks' => { 'feuer' => 'E' } }, ['feuer', nil, '']) == 0
end

puts '== Zustands-Ränge (XP: state_ranks A..F) =='
check('A..F ergeben 100/80/60/40/20/0') do
  %w[A B C D E F].map { |r| Combat::STATE_RANKS[r] } == [100, 80, 60, 40, 20, 0]
end
check('Zustandsrang wird gelesen') do
  Combat.state_rate({ 'state_ranks' => { 'gift' => 'D' } }, 'gift') == 40
end
check('Immunität F = 0') do
  Combat.state_rate({ 'state_ranks' => { 'schlaf' => 'F' } }, 'schlaf') == 0
end
check('ohne state_ranks gilt 100') { Combat.state_rate({}, 'gift') == 100 }

puts '== Streuung (XP: variance) =='
check('variance 0 lässt den Wert stehen') { Combat.streuung(20, 0) == 20 }
check('Mitte (0.5) trifft den Grundwert') { Combat.streuung(100, 15, 0.5) == 100 }
check('untere Grenze = -Amplitude') { Combat.streuung(100, 15, 0.0) == 85 }
check('obere Grenze = +Amplitude') { Combat.streuung(100, 15, 1.0) == 115 }
check('negative Streuung wirkt wie keine') { Combat.streuung(-40, 0) == -40 }
check('Werte unter 1 werden nicht gestreut') { Combat.streuung(0, 50, 0.9) == 0 }
check('Wurf wird auf 0..1 geklemmt') { Combat.streuung(100, 10, 5.0) == 110 }

puts '== Treffer und Ausweichen (XP: hit / 4 * eva) =='
check('hit 100 trifft immer') { Combat.trifft?(100, 100, [0, 99]) }
check('Erfolgsrate 0 misslingt immer') { !Combat.trifft?(100, 0, [0, 0]) }
check('Erfolgsrate 50: Wurf 50 misslingt') { !Combat.trifft?(100, 50, [50, 0]) }
check('Erfolgsrate 50: Wurf 49 gelingt') { Combat.trifft?(100, 50, [49, 0]) }
check('Anwender-hit 0 verfehlt immer') { !Combat.trifft?(0, 100, [0, 0]) }
check('Trefferwurf zählt gegen Anwender-hit') { !Combat.trifft?(60, 100, [0, 60]) }
check('Anteil-Wurf 0.5 wird zu 50 Prozent') { Combat.trifft?(100, 100, [0.5, 0.5]) }
check('eva 0 weicht nie aus') { !Combat.ausweichen?(0, wurf: 0) }
check('eva 10 = 40 Prozent Chance') do
  Combat.ausweichen?(10, wurf: 39) && !Combat.ausweichen?(10, wurf: 40)
end
check('Ausweichen ist auf 100 gedeckelt') { Combat.ausweichen?(999, wurf: 99) }
check('nicht körperlich weicht niemand aus') do
  !Combat.ausweichen?(50, koerperlich: false, wurf: 0)
end

puts '== Parameter und Ausrüstung =='
TEILE = {
  'weapon' => { 'rune_blade' => { 'kind' => 'weapon', 'atk' => 12, 'str_plus' => 4,
                                 'element_set' => ['feuer'] } },
  'armor' => { 'warded_cloak' => { 'kind' => 'armor', 'def' => 8, 'eva' => 3,
                                  'int_plus' => 2 } }
}.freeze
NACH = lambda do |art, id|
  (TEILE[art] || {})[id]
end
check('ohne Ausrüstung sind alle Boni 0') do
  Combat.ausruestung_boni({}, &NACH).values.all?(&:zero?)
end
check('Waffen-atk und Str/2 zählen auf atk') do
  held = { 'equipment' => { 'weapon' => 'rune_blade' } }
  Combat.ausruestung_boni(held, &NACH)['atk'] == 14
end
check('Rüstungs-def und -eva kommen an') do
  held = { 'equipment' => { 'armor' => 'warded_cloak' } }
  boni = Combat.ausruestung_boni(held, &NACH)
  boni['def'] == 8 && boni['eva'] == 3
end
check('Int/2 zählt auf spi (mdef)') do
  held = { 'equipment' => { 'armor' => 'warded_cloak' } }
  Combat.ausruestung_boni(held, &NACH)['spi'] == 1
end
check('leere Slots werden übersprungen') do
  held = { 'equipment' => { 'weapon' => nil, 'armor' => '' } }
  Combat.ausruestung(held, &NACH).empty?
end
check('Waffen-Elemente werden gelesen') do
  held = { 'equipment' => { 'weapon' => 'rune_blade' } }
  Combat.waffen_elemente(held, &NACH) == ['feuer']
end
check('XP-Grundwerte Str/Dex/Agi/Int werden abgeleitet') do
  werte = Combat.parameter({ 'str' => 20, 'dex' => 16, 'agi' => 8, 'int' => 10 }, &NACH)
  werte['str'] == 20 && werte['dex'] == 16 && werte['agi'] == 8 && werte['int'] == 10
end
check('ohne XP-Grundwerte wird aus atk/agi/spi zurückgerechnet') do
  werte = Combat.parameter({ 'atk' => 14, 'agi' => 8, 'spi' => 4 }, &NACH)
  werte['str'] == 28 && werte['dex'] == 16 && werte['int'] == 8
end
check('XP-hit startet bei 100, eva nur aus Rüstung/Gegnerfeld') do
  werte = Combat.parameter({ 'agi' => 40 }, &NACH)
  werte['hit'] == 100 && werte['eva'].zero?
end
check('Gegner-eva wird übernommen') do
  Combat.parameter({ 'eva' => 5 }, &NACH)['eva'] == 5
end
check('Ausrüstung erhöht die XP-Grundwerte (str_plus)') do
  held = { 'str' => 20, 'equipment' => { 'weapon' => 'rune_blade' } }
  Combat.parameter(held, &NACH)['str'] == 24
end

puts '== B5: Editor-Ausrüstung und Kampfposition =='
# F9 pflegt andere Feldnamen als die XP-Daten: kind = Waffenart (sword/axe/…),
# spi/agi statt int_plus/agi_plus, dazu slot bei Rüstungen. Beides muss wirken.
EDITOR_TEILE = {
  'weapon' => { 'schwert' => { 'kind' => 'sword', 'atk' => 9, 'spi' => 4, 'agi' => 3,
                               'element_set' => ['feuer'] } },
  'armor' => { 'helm' => { 'slot' => 'head', 'def' => 5, 'spi' => 2, 'agi' => 1 } },
  'accessory' => { 'ring' => { 'slot' => 'accessory', 'agi' => 4 } }
}.freeze
NACH_EDITOR = lambda do |art, id|
  (EDITOR_TEILE[art] || {})[id]
end
check('Waffe am Waffenplatz erkannt, auch mit kind = sword') do
  Combat.waffe?({ 'equip_slot' => 'weapon', 'kind' => 'sword' }) &&
    Combat.waffe?({ 'kind' => 'weapon' }) &&
    !Combat.waffe?({ 'equip_slot' => 'armor', 'kind' => 'armor' }) &&
    !Combat.waffe?(nil)
end
check('ausruestung merkt den Platz, ohne das Datenfeld slot zu überschreiben') do
  teil = Combat.ausruestung({ 'equipment' => { 'armor' => 'helm' } }, &NACH_EDITOR).first
  teil['equip_slot'] == 'armor' && teil['slot'] == 'head'
end
check('Editor-Waffe bringt atk und ihr Element') do
  held = { 'equipment' => { 'weapon' => 'schwert' } }
  Combat.ausruestung_boni(held, &NACH_EDITOR)['atk'] == 9 &&
    Combat.waffen_elemente(held, &NACH_EDITOR) == ['feuer']
end
check('Editor-spi zählt wie int_plus auf spi') do
  held = { 'equipment' => { 'weapon' => 'schwert', 'armor' => 'helm' } }
  Combat.ausruestung_boni(held, &NACH_EDITOR)['spi'] == 3   # (4 + 2) / 2
end
check('Editor-agi zählt wie agi_plus') do
  held = { 'equipment' => { 'weapon' => 'schwert', 'accessory' => 'ring' } }
  Combat.parameter(held, &NACH_EDITOR)['agi'] == 8 + 3 + 4
end
check('XP-Feldnamen haben Vorrang vor den Editor-Feldern') do
  teile = [{ 'str_plus' => 4, 'str' => 99, 'int_plus' => 2, 'spi' => 99,
             'agi_plus' => 1, 'agi' => 99 }]
  Combat.ausruestung_summe(teile, 'str_plus', 'str') == 4 &&
    Combat.ausruestung_summe(teile, 'int_plus', 'spi') == 2 &&
    Combat.ausruestung_summe(teile, 'agi_plus', 'agi') == 1
end
check('fehlende Felder bleiben 0, auch mit Alternative') do
  Combat.ausruestung_summe([{ 'atk' => 3 }], 'str_plus', 'str').zero?
end
check('Editor-Waffe ersetzt den atk-Grundwert in parameter') do
  held = { 'atk' => 2, 'int' => 10, 'equipment' => { 'weapon' => 'schwert' } }
  werte = Combat.parameter(held, &NACH_EDITOR)
  werte['int'] == 14 && werte['atk'] >= 9 + 10
end
check('Kampfposition: vorn voll, hinten gedämpft') do
  Combat.positions_schutz('front') == 100 &&
    Combat.positions_schutz('middle') == 85 &&
    Combat.positions_schutz('back') == 70
end
check('Kampfposition ist tolerant gegen Schreibweise und Leerfelder') do
  Combat.positions_schutz(' BACK ') == 70 &&
    Combat.positions_schutz(nil) == 100 &&
    Combat.positions_schutz('') == 100 &&
    Combat.positions_schutz('daneben') == 100
end

puts '== Zustandsraten und Folgewirkungen =='
check('ohne Zustände bleibt der Wert') { Combat.mit_zustandsraten(50, [], 'atk') == 50 }
check('atk_rate 150 erhöht um die Hälfte') do
  Combat.mit_zustandsraten(20, [{ 'atk_rate' => 150 }], 'atk') == 30
end
check('atk_rate 50 halbiert') do
  Combat.mit_zustandsraten(20, [{ 'atk_rate' => 50 }], 'atk') == 10
end
check('mehrere Raten werden multipliziert (XP)') do
  Combat.mit_zustandsraten(100, [{ 'atk_rate' => 50 }, { 'atk_rate' => 50 }], 'atk') == 25
end
check('Rate 0 ergibt 0, nie negativ') do
  Combat.mit_zustandsraten(100, [{ 'atk_rate' => 0 }], 'atk').zero?
end
check('andere Felder wirken nicht auf atk') do
  Combat.mit_zustandsraten(20, [{ 'pdef_rate' => 200 }], 'atk') == 20
end
check('plus/minus_state_set werden gelesen') do
  plus, minus = Combat.zustandsfolge({ 'plus_state_set' => ['wut'], 'minus_state_set' => %w[schlaf stille] })
  plus == ['wut'] && minus == %w[schlaf stille]
end
check('ohne Folgewirkung zwei leere Listen') do
  Combat.zustandsfolge({}) == [[], []]
end

puts($fail.zero? ? 'COMBAT-TEST OK (0 Fehler)' : "COMBAT-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
