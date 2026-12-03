#encoding: utf-8
# ============================================================================
#  B5: das F9-Register "Tilesets" wirkt als Boden-Vorlage.
#     ruby -I game/engine tools/tilesets_test.rb
#
#  Prüft ohne Engine: Vorlage finden (Name/Schlüssel/Nummer), Projektvorgabe,
#  Vorrang der Kartenwerte und die Texturpalette für F7.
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

VORLAGEN = [
  { 'id' => 1, 'name' => 'Dorf', 'texture' => 'gras', 'tile' => 2.0,
    'splats' => %w[weg laub] },
  { 'id' => 2, 'name' => 'Hoehle', 'key' => 'tileset/hoehle', 'texture' => 'fels',
    'tile' => 1.5, 'splats' => ['weg', 'fels', ''] },
  { 'id' => 3, 'name' => 'Ohne Werte' }
].freeze

module Database
  @db = { 'tilesets' => VORLAGEN }
  class << self
    attr_accessor :db
    def database = @db
  end
end

require 'tilesets'

puts '== Vorlage finden =='
check('Nummer, Name und Schlüssel treffen dieselbe Vorlage') do
  Tilesets.defi(2)['name'] == 'Hoehle' && Tilesets.defi('2')['id'] == 2 &&
    Tilesets.defi('HOEHLE')['id'] == 2 && Tilesets.defi('tileset/hoehle')['id'] == 2
end
check('unbekannt, leer und 0 ergeben keine Vorlage') do
  Tilesets.defi(99).nil? && Tilesets.defi('').nil? &&
    Tilesets.defi(nil).nil? && Tilesets.defi('0').nil?
end
check('ohne Register gibt es keine Vorlagen') do
  Database.db = {}
  ergebnis = Tilesets.liste.empty? && Tilesets.defi('Dorf').nil? &&
             Tilesets.fuer({}).nil?
  Database.db = { 'tilesets' => 'kaputt' }
  ergebnis && Tilesets.liste.empty?
ensure
  Database.db = { 'tilesets' => VORLAGEN }
end
check('kaputte Einträge werden übersprungen') do
  Database.db = { 'tilesets' => ['kaputt', VORLAGEN[0]] }
  ergebnis = Tilesets.liste.size == 1 && Tilesets.defi('Dorf')['id'] == 1
  Database.db = { 'tilesets' => VORLAGEN }
  ergebnis
end

puts '== Vorlage einer Karte =='
check('terrain.tileset nennt die Vorlage') do
  Tilesets.fuer({ 'terrain' => { 'tileset' => 'Hoehle' } })['id'] == 2
end
check('auch ein Kartenfeld tileset außerhalb des Geländes gilt') do
  Tilesets.fuer({ 'tileset' => 2 })['id'] == 2
end
check('ohne Namen gilt die erste Vorlage als Projektvorgabe') do
  Tilesets.fuer({})['id'] == 1 && Tilesets.fuer({ 'terrain' => {} })['id'] == 1
end
check('ein unbekannter Name fällt nicht auf die Projektvorgabe zurück') do
  Tilesets.fuer({ 'terrain' => { 'tileset' => 'gibtsnicht' } }).nil?
end
check('eine Karte ohne Objekt ist keine Vorlage') { Tilesets.fuer(nil).nil? }

puts '== Bodenwerte =='
check('Kartenwerte haben Vorrang vor der Vorlage') do
  karte = { 'terrain' => { 'tileset' => 'Hoehle', 'texture' => 'weg', 'tile' => 3.0 } }
  Tilesets.boden(karte) == ['weg', 3.0]
end
check('die Vorlage füllt, was die Karte nicht pflegt') do
  karte = { 'terrain' => { 'tileset' => 'Hoehle', 'tile' => 4.0 } }
  Tilesets.boden(karte) == ['fels', 4.0] &&
    Tilesets.boden({ 'terrain' => { 'tileset' => 'Hoehle' } }) == ['fels', 1.5]
end
check('ohne Vorlage und ohne Kartenwert gilt die eingebaute Vorgabe') do
  Database.db = {}
  ergebnis = Tilesets.boden({}) == ['gras', 2.0] &&
             Tilesets.boden({ 'terrain' => {} }) == ['gras', 2.0]
  Database.db = { 'tilesets' => VORLAGEN }
  ergebnis
end
check('eine Vorlage ohne Werte lässt die eingebaute Vorgabe gelten') do
  Tilesets.boden({ 'terrain' => { 'tileset' => 'Ohne Werte' } }) == ['gras', 2.0]
end
check('ein ungültiger Kartenwert bleibt zur Prüfung stehen') do
  karte = { 'terrain' => { 'texture' => '', 'tile' => 'breit' } }
  Tilesets.boden(karte) == ['', 'breit']
end
check('die Projektvorgabe gilt auch für eine Karte ohne Gelände-Abschnitt') do
  Tilesets.boden({ 'name' => 'Dorf' }) == ['gras', 2.0]
end

puts '== Palette für F7 =='
check('Basistextur zuerst, Zusatztexte danach, ohne Doppelte') do
  Tilesets.palette(Tilesets.defi('Hoehle')) == %w[fels weg]
end
check('leere Namen fallen weg') do
  Tilesets.palette({ 'texture' => '  ', 'splats' => ['weg', '', nil] }) == ['weg']
end
check('ohne Vorlage ist die Palette leer') do
  Tilesets.palette(nil).empty? && Tilesets.palette({}).empty?
end

# --- B7: weiche Boden-Übergänge und Tileset-Bild -----------------------------
puts '== B7: Uebergangsbreite und Tileset-Bild =='
check('ohne Angabe gilt der weiche Standard') do
  Tilesets.uebergang({}) == Tilesets::STANDARD_UEBERGANG
end
check('Kartenwert schlaegt die Vorlage') do
  Tilesets.uebergang({ 'terrain' => { 'tileset' => 'Dorf', 'blend' => 3.0 } }) == 3.0
end
check('Vorlagenwert gilt ohne Kartenwert') do
  Database.db = { 'tilesets' => [{ 'id' => 1, 'name' => 'Weich', 'blend' => 2.5 }] }
  Tilesets.uebergang({ 'terrain' => { 'tileset' => 'Weich' } }) == 2.5
end
check('Blend 0 heisst harte Kanten und bleibt 0') do
  Tilesets.uebergang({ 'terrain' => { 'blend' => 0 } }) == 0
end
check('negative Breite wird zu harten Kanten') do
  Tilesets.uebergang({ 'terrain' => { 'blend' => -4 } }) == 0.0
end
check('zu grosse Breite wird begrenzt') do
  Tilesets.uebergang({ 'terrain' => { 'blend' => 999 } }) == Tilesets::MAX_UEBERGANG
end
check('unbrauchbare Angaben fallen auf den Standard') do
  Tilesets.uebergang({ 'terrain' => { 'blend' => 'breit' } }) == Tilesets::STANDARD_UEBERGANG &&
    Tilesets.uebergang({ 'terrain' => { 'blend' => Float::NAN } }) == Tilesets::STANDARD_UEBERGANG &&
    Tilesets.uebergang({ 'terrain' => { 'blend' => Float::INFINITY } }) == Tilesets::STANDARD_UEBERGANG
end
check('eine Karte ohne Hash liefert den Standard') do
  Tilesets.uebergang(nil) == Tilesets::STANDARD_UEBERGANG
end
check('Tileset-Bild kommt aus der Vorlage') do
  Database.db = { 'tilesets' => [{ 'id' => 1, 'name' => 'Welt',
                                   'image' => 'pictures/tilesets/welt.png' }] }
  Tilesets.bild({ 'terrain' => { 'tileset' => 'Welt' } }) == 'pictures/tilesets/welt.png' &&
    Tilesets.bild(Tilesets.defi('Welt')) == 'pictures/tilesets/welt.png'
end
check('ohne Bild oder mit Leere gibt es kein Raster') do
  Tilesets.bild({}).nil? && Tilesets.bild(nil).nil? &&
    Tilesets.bild({ 'image' => '   ' }).nil?
end
check('Ausbruch aus dem Projektordner wird abgelehnt') do
  Tilesets.bild({ 'image' => '../../windows/x.png' }).nil? &&
    Tilesets.bild({ 'image' => '/absolut/x.png' }).nil? &&
    Tilesets.bild({ 'image' => 'C:/x.png' }).nil? &&
    Tilesets.bild({ 'image' => 'pictures\\x.png' }).nil?
end
check('eigene Vorlagenfelder bleiben unberuehrt') do
  Database.db = { 'tilesets' => [{ 'id' => 9, 'name' => 'Eigen', 'texture' => 'moos',
                                   'tile' => 3.0, 'mein_feld' => 'bleibt' }] }
  eigener = Tilesets.defi('Eigen')
  Tilesets.boden({ 'terrain' => { 'tileset' => 'Eigen' } }) == ['moos', 3.0] &&
    eigener['mein_feld'] == 'bleibt' &&
    Tilesets.uebergang({ 'terrain' => { 'tileset' => 'Eigen' } }) == Tilesets::STANDARD_UEBERGANG
end

puts($fail.zero? ? 'TILESETS-TEST OK (0 Fehler)' : "TILESETS-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
