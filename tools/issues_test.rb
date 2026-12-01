#encoding: utf-8
# ============================================================================
#  Kopfloser Test für das Laufzeit-Backlog des Spiels (Etappe 18h).
#  Lässt sich ohne Engine starten:
#     ruby -I game/engine tools/issues_test.rb
#  Exit-Code 0 = alles grün.
#
#  Geprüft: Issues-Modul (report/clear/dump), Interpreter meldet unbekannte
#  Kommandos, Scripts meldet fehlende/defekte Scripts, Party meldet
#  unbekannte Items, Weather meldet unbekannte Typen, issues.json entsteht.
# ============================================================================

module Rune
  ROOT = File.expand_path('..', __dir__)
  LOGGED = []
  @press = false

  def self.press=(v)
    @press = v
  end

  module Log
    def self.info(m) = LOGGED << "info  #{m}"
    def self.warn(m) = LOGGED << "warn  #{m}"
    def self.error(m) = LOGGED << "error #{m}"
  end

  module Input
    def self.pressed?(_key) = Rune.instance_variable_get(:@press)
  end

  module Gfx
    def self.box(*_a) = nil
    def self.texture(*_a) = nil
  end
end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
require 'data'
require 'state'
require 'issues'
require 'party'
require 'event'
require 'interpreter'
require 'effects'
require 'weather'
require 'scripts'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
end

# In ein temporäres Arbeitsverzeichnis wechseln, damit issues.json dort landet.
require 'tmpdir'
Dir.mktmpdir('issues_test') do |tmp|
  Dir.chdir(tmp) do
    GameState.reset!({})

    # --- Grundfunktionen -----------------------------------------------------
    Issues.clear!
    check('Start: Backlog leer') { Issues.count.zero? }
    check('Start: keine issues.json') { !File.exist?('log/issues.json') }

    e = Issues.report('Test', 'etwas stimmt nicht')
    check('report liefert Eintrag') { e.is_a?(Hash) && e['area'] == 'Test' }
    check('Backlog zählt 1') { Issues.count == 1 }
    check('warn im Log') { Rune::LOGGED.grep(/Backlog.*Test/).any? }
    check('issues.json geschrieben') { File.exist?('log/issues.json') }
    check('log/ Verzeichnis angelegt') { Dir.exist?('log') }

    Issues.report('Test', 'schlimmer', severity: 'error')
    check('error-Eintrag im Log') { Rune::LOGGED.grep(/error .*Backlog.*schlimmer/).any? }
    data = JSON.parse(File.read('log/issues.json'))
    check('issues.json: 2 Einträge') { data['issues'].size == 2 }
    check('issues.json: severity error') { data['issues'][1]['severity'] == 'error' }

    Issues.clear!
    check('clear! leert und löscht') { Issues.count.zero? && !File.exist?('log/issues.json') }

    # --- B8: Severity-Filter, Zähler und Ort für die F10-Problemliste --------
    Issues.clear!
    Issues.report('Karte', 'Blockzone am Start', severity: 'error',
                  location: { 'map' => 'welt01', 'event' => 'waechter', 'path' => 'commands[2]' })
    Issues.report('Karte', 'unbenutztes Event', severity: 'warn', location: { map: 'welt01' })
    Issues.report('Party', 'unbekanntes Item', severity: 'warn')
    check('B8: filter nur Fehler') { Issues.filter(severity: 'error').size == 1 }
    check('B8: filter nur Warnungen') { Issues.filter(severity: 'warn').size == 2 }
    check('B8: filter alle') { Issues.filter.size == 3 }
    check('B8: filter nach Bereich (Teilstring, ohne Case)') do
      Issues.filter(area: 'kart').size == 2 && Issues.filter(severity: 'warn', area: 'party').size == 1
    end
    check('B8: counts zählt Fehler/Warnungen/gesamt') do
      Issues.counts == { 'error' => 1, 'warn' => 2, 'total' => 3 }
    end
    check('B8: location wird übernommen (String- und Symbol-Schlüssel)') do
      ort = Issues.all[0]['location']
      ort == { 'map' => 'welt01', 'event' => 'waechter', 'path' => 'commands[2]' } &&
        Issues.all[1]['location'] == { 'map' => 'welt01' }
    end
    check('B8: ohne location bleibt das Format unverändert') { !Issues.all[2].key?('location') }
    check('B8: location steht in issues.json') do
      JSON.parse(File.read('log/issues.json'))['issues'][0]['location']['event'] == 'waechter'
    end
    Issues.clear!

    # --- Interpreter meldet unbekannte Kommandos -----------------------------
    interp = Interpreter.new
    interp.start([{ 'cmd' => 'quatsch' }, { 'cmd' => 'text', 'lines' => ['weiter'] }])
    interp.update(0.016)
    check('Interpreter lief weiter') { interp.message == ['weiter'] }
    Rune.press = true
    interp.update(0.016)
    Rune.press = false
    check('Interpreter meldete unbekanntes Kommando') do
      Issues.all.any? { |i| i['area'] == 'Interpreter' && i['message'].include?('quatsch') }
    end

    # --- Scripts meldet fehlende und defekte Scripts -------------------------
    Scripts.instance_variable_set(:@defs, {})
    ok = Scripts.run('gibtsnicht')
    check('fehlendes Script -> false') { ok == false }
    check('fehlendes Script gemeldet') do
      Issues.all.any? { |i| i['area'] == 'Scripts' && i['message'].include?('gibtsnicht') }
    end
    ok = Scripts.run_code('kaputt', 'raise "boom"')
    check('defektes Inline-Script -> false') { ok == false }
    check('defektes Script als error gemeldet') do
      Issues.all.any? { |i| i['severity'] == 'error' && i['message'].include?('boom') }
    end

    # --- Party meldet unbekannte Items ---------------------------------------
    Party.setup({ 'actors' => [], 'items' => [] })
    Party.use_item('gibtsnicht')
    check('unbekanntes Item gemeldet') do
      Issues.all.any? { |i| i['area'] == 'Party' && i['message'].include?('gibtsnicht') }
    end

    # --- Weather meldet unbekannte Typen -------------------------------------
    Weather.set('orkan')
    check('unbekannter Wetter-Typ gemeldet') do
      Issues.all.any? { |i| i['area'] == 'Wetter' && i['message'].include?('orkan') }
    end
    check('Wetter fällt auf kein zurück') { Weather.type == 'kein' }
    Weather.set('regen')
    check('bekannter Typ meldet nichts') do
      Issues.all.none? { |i| i['area'] == 'Wetter' && i['message'].include?('regen') }
    end

    # --- Abschlussstand in der Datei -----------------------------------------
    Issues.dump!
    data = JSON.parse(File.read('log/issues.json'))
    check('issues.json enthält alle Bereiche') do
      (data['issues'].map { |i| i['area'] } & %w[Interpreter Scripts Party Wetter]).size == 4
    end
  end
end

puts($fail.zero? ? 'ISSÜS-TEST OK (0 Fehler)' : "ISSÜS-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
