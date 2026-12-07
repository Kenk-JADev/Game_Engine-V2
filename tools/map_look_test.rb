#encoding: utf-8
# ============================================================================
#  Kopfloser Test für die Karten-Optik (Etappe B-Optik, game/engine/map_look.rb).
#
#     ruby -I game/engine tools/map_look_test.rb
#  Exit-Code 0 = alles grün.
#
#  Geprüft wird der Vertrag nach außen:
#    - ohne "look" bleibt die Post-Kette AUS (kein geändertes Bild),
#    - Presets liefern vollständige, geklemmte Einstellungen,
#    - einzelne Felder überschreiben das Preset, falsche Typen werden zu
#      Warnungen statt zu einem Fehler,
#    - "aus"/"keine"/"none" schaltet bewusst ab,
#    - unbekannte Felder/Presets erzeugen genau eine Warnung.
#  Die Bindung an den Renderer (Rune::Gfx.post) prüft der zweite Abschnitt mit
#  einer Attrappe, weil der echte Renderer D3D braucht.
# ============================================================================

ROOT = File.expand_path('..', __dir__)
$LOAD_PATH.unshift(File.join(ROOT, 'game', 'engine'))

require 'json'
require 'map_look'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

# ------------------------------------------------------------- Grundvertrag
puts '== Grundvertrag =='
check('ohne look: Post-Kette aus') { MapLook.post_settings(nil) == [nil, []] }
check('look = false: Post-Kette aus') { MapLook.post_settings(false) == [nil, []] }
check('leerer look-Hash: Post-Kette aus') { MapLook.post_settings({}) == [nil, []] }
check('look ist eine Liste: Warnung statt Absturz') do
  post, warnungen = MapLook.post_settings([1, 2])
  post.nil? && warnungen.size == 1
end

# ------------------------------------------------------------------ Presets
puts
puts '== Presets =='
MapLook.preset_names.each do |name|
  check("Preset '#{name}' ist vollständig und klemmbar") do
    post, warnungen = MapLook.post_settings('preset' => name)
    return false if post.nil? || !warnungen.empty?

    post.key?('color') && post.key?('bloom') &&
      post.values_at('bloom_intensity', 'vignette_intensity', 'saturation',
                     'contrast').compact.all? { |v| v.is_a?(Float) && v >= 0.0 }
  end
end
check('Preset-Auswahl ist stabil sortiert (Editor-Reihenfolge)') do
  MapLook.preset_names == %w[natuerlich lebendig warm kalt nacht traum film]
end
check('jedes Preset schaltet mindestens Bloom oder Farbe an') do
  MapLook.preset_names.all? { |n| MapLook.post_settings('preset' => n).first['color'] }
end
check('aus/keine/none/off schalten ab') do
  MapLook::AUS.all? { |w| MapLook.post_settings('preset' => w) == [nil, []] }
end
check('Preset-Daten sind unveränderlich (Kopie je Aufruf)') do
  MapLook.preset('nacht').clear
  MapLook.preset('nacht').key?('bloom')
end

# ------------------------------------------------------- Feld-Überschreibung
puts
puts '== Felder überschreiben das Preset =='
check('bloom überschreibt den Preset-Wert') do
  post, = MapLook.post_settings('preset' => 'lebendig', 'bloom' => 0.1)
  (post['bloom_intensity'] - 0.1).abs < 1e-9
end
check('Werte werden geklemmt (saturation 9 -> 2)') do
  post, = MapLook.post_settings('look' => nil) # nur Form prüfen
  post2, = MapLook.post_settings('saturation' => 9)
  post.nil? && (post2['saturation'] - 2.0).abs < 1e-9
end
check('negative Werte werden geklemmt (brightness -9 -> -1)') do
  post, = MapLook.post_settings('preset' => 'natuerlich', 'brightness' => -9)
  (post['brightness'] - -1.0).abs < 1e-9
end
check('Schalter false entfernt den Effekt') do
  post, = MapLook.post_settings('preset' => 'lebendig', 'smaa' => false, 'ao' => false)
  !post.key?('smaa') && !post.key?('ao') && post.key?('bloom')
end
check('outline lässt sich einschalten') do
  post, = MapLook.post_settings('preset' => 'film', 'outline' => true)
  post['outline'] == true
end
check('dof setzt die Tiefenschärfe-Intensität') do
  post, = MapLook.post_settings('dof' => 0.5)
  (post['dof_intensity'] - 0.5).abs < 1e-9 && post['color']
end

# --------------------------------------------------------------- Warnungen
puts
puts '== Fehlerhafte Angaben sind Warnungen, kein Absturz =='
check('unbekanntes Feld wird gemeldet') do
  _, warnungen = MapLook.post_settings('preset' => 'nacht', 'bloomm' => 1)
  warnungen.size == 1 && warnungen.first.include?('bloomm')
end
check('unbekanntes Preset wird gemeldet, Felder gelten weiter') do
  post, warnungen = MapLook.post_settings('preset' => 'gibtsnicht', 'bloom' => 0.3)
  warnungen.size == 1 && warnungen.first.include?('gibtsnicht') &&
    (post['bloom_intensity'] - 0.3).abs < 1e-9
end
check('Text statt Zahl wird gemeldet') do
  _, warnungen = MapLook.post_settings('preset' => 'warm', 'bloom' => 'viel')
  warnungen.size == 1 && warnungen.first.include?('bloom')
end
check('unendlich/NaN wird nicht übernommen') do
  post, = MapLook.post_settings('preset' => 'warm', 'bloom' => Float::INFINITY)
  post['bloom_intensity'] <= 2.0
end

# ------------------------------------------------------------ Kurzbeschreibung
puts
puts '== Beschreibung fürs Log =='
check('ohne Optik: aus') { MapLook.beschreibung(nil) == 'aus' }
check('nacht nennt Bloom und Farbe') do
  text = MapLook.beschreibung('preset' => 'nacht')
  text.include?('Bloom') && text.include?('Farbe')
end
check('traum nennt die Tiefenschärfe') { MapLook.beschreibung('preset' => 'traum').include?('Tiefe') }

# ------------------------------------------- Anwendung auf Rune::Gfx.post
puts
puts '== Anwendung (Attrappe statt Renderer) =='
module Rune
  module Log
    @meldungen = []
    class << self
      attr_reader :meldungen
    end
    def self.info(m)
      @meldungen << [:info, m]
    end

    def self.warn(m)
      @meldungen << [:warn, m]
    end
  end
  module Gfx
    @post = nil
    class << self
      attr_reader :post
    end
    def self.post=(v)
      @post = v
    end
  end
end

# Nur die Optik-Teile aus main.rb laden: Game ist sonst zu groß für diesen Test.
quelle = File.read(File.join(ROOT, 'game', 'main.rb'), encoding: 'utf-8')
ab = quelle[/  # B-Optik: der optionale "look"-Block.*?\n  def self\.toggle_look!.*?\n  end\n/m]
raise 'Optik-Abschnitt in main.rb nicht gefunden' if ab.nil?

aufnahme = Module.new do
  class << self
    attr_accessor :map_look, :look_aus, :map, :project_name
  end

  # Aufzeichnen statt wirklich in ein Projekt schreiben.
  def self.gespeichert
    @gespeichert ||= []
  end

  def self.look_einstellung_speichern(aus)
    gespeichert << aus
    true
  end
end
aufnahme.module_eval(ab, 'game/main.rb', 1)

check('apply_map_look setzt Rune::Gfx.post aus dem Preset') do
  aufnahme.map = { 'name' => 'Test' }
  aufnahme.look_aus = false
  aufnahme.apply_map_look('preset' => 'lebendig')
  Rune::Gfx.post.is_a?(Hash) && Rune::Gfx.post['bloom'] == true &&
    (Rune::Gfx.post['saturation'] - 1.18).abs < 1e-9
end
check('Karte ohne look schaltet die Kette ab') do
  aufnahme.apply_map_look(nil)
  Rune::Gfx.post.nil?
end
check('@look_aus überstimmt die Karte') do
  aufnahme.apply_map_look('preset' => 'nacht')
  danach = Rune::Gfx.post
  aufnahme.look_aus = true
  aus = aufnahme.apply_map_look('preset' => 'nacht')
  aus == false && Rune::Gfx.post.nil? && !danach.nil?
end
check('set_look_aus schaltet wieder an und merkt sich das') do
  aufnahme.look_aus = false
  aufnahme.map = { 'name' => 'Test' }
  aufnahme.apply_map_look('preset' => 'nacht')
  aufnahme.gespeichert.clear
  an = aufnahme.set_look_aus(true) == false && aufnahme.look_aus && Rune::Gfx.post.nil?
  zurueck = aufnahme.set_look_aus(false) && !aufnahme.look_aus && Rune::Gfx.post.is_a?(Hash)
  an && zurueck && aufnahme.gespeichert == [true, false]
end
check('Warnungen landen im Log') do
  Rune::Log.meldungen.clear
  aufnahme.look_aus = false
  aufnahme.apply_map_look('preset' => 'nacht', 'quatsch' => 1)
  Rune::Log.meldungen.any? { |stufe, text| stufe == :warn && text.include?('quatsch') }
end
check('Log nennt die aktiven Effekte') do
  Rune::Log.meldungen.clear
  aufnahme.apply_map_look('preset' => 'traum')
  Rune::Log.meldungen.any? { |_, text| text.include?('Karten-Optik') && text.include?('Tiefe') }
end

puts
if $fail.zero?
  puts 'MAP-LOOK-TEST OK (0 Fehler)'
  exit 0
else
  puts "MAP-LOOK-TEST FEHLGESCHLAGEN (#{$fail} Fehler)"
  exit 1
end
