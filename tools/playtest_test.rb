#encoding: utf-8
# ============================================================================
#  B8: Playtest-Optionen auf der Engine-Seite (game/engine/playtest.rb).
#
#  Prüft ohne Fenster: Lesen/Löschen der Umgebung, Prüfung unbrauchbarer
#  Angaben, Vorrang vor dem Projektstart, Debug-Global und Kampf-Test.
#
#     ruby -I game/engine tools/playtest_test.rb
#  Exit-Code 0 = alles grün.
# ============================================================================

ROOT = File.expand_path('..', __dir__)
$LOAD_PATH.unshift(File.join(ROOT, 'game', 'engine'))

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError, ScriptError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message.to_s[0, 160]})"
  $fail += 1
end

# Protokoll für Warnungen und Kampfstarts, ohne die echte Engine zu laden.
module Rune
  module Log
    class << self
      attr_accessor :meldungen
      def warn(text)
        (@meldungen ||= []) << text
      end

      def info(_text) = nil
    end
  end
end
Rune::Log.meldungen = []

module Battle
  class << self
    attr_accessor :starts
    def start(troop, can_escape: true, can_lose: false)
      (@starts ||= []) << { troop: troop, escape: can_escape, lose: can_lose }
      true
    end
  end
end
Battle.starts = []

require 'playtest'

OPTIONEN = Playtest::OPTIONEN

def mit_umgebung(werte)
  gesichert = OPTIONEN.to_h { |name| [name, ENV[name]] }
  OPTIONEN.each { |name| ENV.delete(name) }
  werte.each { |name, wert| ENV[name] = wert }
  Playtest.read_environment!
  yield
ensure
  OPTIONEN.each { |name| ENV.delete(name) }
  gesichert.each { |name, wert| ENV[name] = wert unless wert.nil? }
  Playtest.reset!
end

puts '== B8: Vorgaben aus der Umgebung =='
check('ohne Variablen bleibt alles beim bisherigen Start') do
  mit_umgebung({}) do
    !Playtest.options? && Playtest.position.nil? && Playtest.yaw.nil? &&
      !Playtest.title? && !Playtest.debug? && !Playtest.battle?
  end
end
check('die Vorgaben werden einmal gelesen und gelöscht') do
  mit_umgebung('RUNE_PLAYTEST_START_X' => '1.5', 'RUNE_PLAYTEST_START_Z' => '-2',
               'RUNE_PLAYTEST_DEBUG' => '1') do
    Playtest.position == { 'x' => 1.5, 'z' => -2.0 } && Playtest.debug? &&
      OPTIONEN.none? { |name| ENV.key?(name) }
  end
end
check('ein zweites Lesen findet nichts mehr (F5 wiederholt nicht)') do
  mit_umgebung('RUNE_PLAYTEST_START_X' => '3', 'RUNE_PLAYTEST_START_Z' => '4') do
    Playtest.read_environment!
    Playtest.position.nil? && !Playtest.options?
  end
end
check('Titel und Debug sind Schalter mit Wert 1') do
  mit_umgebung('RUNE_PLAYTEST_TITLE' => '1') { Playtest.title? } &&
    mit_umgebung('RUNE_PLAYTEST_TITLE' => '0') { !Playtest.title? } &&
    mit_umgebung('RUNE_PLAYTEST_TITLE' => 'ja') { !Playtest.title? } &&
    mit_umgebung('RUNE_PLAYTEST_DEBUG' => '1') { Playtest.debug? }
end
check('Unicode und Leerzeichen im Truppennamen bleiben exakt') do
  mit_umgebung('RUNE_PLAYTEST_BATTLE' => 'Böse Wölfe ') do
    Playtest.battle? && Playtest.battle_troop == 'Böse Wölfe'
  end
end
check('eine leere Truppe ist kein Kampf-Test') do
  mit_umgebung('RUNE_PLAYTEST_BATTLE' => '   ') { !Playtest.battle? }
end

puts '== B8: unbrauchbare Angaben =='
check('eine Achse allein ergibt keine Position') do
  Rune::Log.meldungen = []
  mit_umgebung('RUNE_PLAYTEST_START_X' => '5') do
    Playtest.position.nil? && Rune::Log.meldungen.any? { |m| m.include?('Startposition') }
  end
end
check('unendliche und zu große Koordinaten werden verworfen') do
  mit_umgebung('RUNE_PLAYTEST_START_X' => 'Infinity', 'RUNE_PLAYTEST_START_Z' => '0') do
    Playtest.position.nil?
  end &&
    mit_umgebung('RUNE_PLAYTEST_START_X' => '1e9', 'RUNE_PLAYTEST_START_Z' => '0') do
      Playtest.position.nil?
    end
end
check('Text statt Zahl wird verworfen, nicht zu 0') do
  mit_umgebung('RUNE_PLAYTEST_START_X' => 'weit', 'RUNE_PLAYTEST_START_Z' => '3') do
    Playtest.position.nil?
  end
end
check('die Grenzwerte selbst sind gültig') do
  mit_umgebung('RUNE_PLAYTEST_START_X' => '1000000', 'RUNE_PLAYTEST_START_Z' => '-1000000') do
    Playtest.position == { 'x' => 1_000_000.0, 'z' => -1_000_000.0 }
  end
end
check('Komma ist keine Zahl (die CLI schreibt immer einen Punkt)') do
  mit_umgebung('RUNE_PLAYTEST_START_X' => '1,5', 'RUNE_PLAYTEST_START_Z' => '2') do
    Playtest.position.nil?
  end
end
check('Blickrichtung wird auf [0, 360) gebracht') do
  mit_umgebung('RUNE_PLAYTEST_YAW' => '-90') { Playtest.yaw == 270.0 } &&
    mit_umgebung('RUNE_PLAYTEST_YAW' => '450') { Playtest.yaw == 90.0 } &&
    mit_umgebung('RUNE_PLAYTEST_YAW' => '360') { Playtest.yaw == 0.0 }
end
check('unbrauchbare Blickrichtung bleibt ohne Wirkung') do
  mit_umgebung('RUNE_PLAYTEST_YAW' => 'links') { Playtest.yaw.nil? }
end
check('Kampf-Test verwirft das Titelbild') do
  Rune::Log.meldungen = []
  mit_umgebung('RUNE_PLAYTEST_TITLE' => '1', 'RUNE_PLAYTEST_BATTLE' => '1') do
    Playtest.battle? && !Playtest.title? &&
      Rune::Log.meldungen.any? { |m| m.include?('schließen sich aus') }
  end
end

puts '== B8: Startvorgabe und Projektstart =='
check('ohne Position bleibt die Projektvorgabe exakt erhalten') do
  projekt = { 'x' => 4, 'z' => 5, 'yaw' => 90 }
  mit_umgebung({}) do
    Playtest.start_override(projekt).equal?(projekt) &&
      Playtest.start_override(nil).nil?
  end
end
check('die Playtest-Position schlägt den Projektstart') do
  projekt = { 'x' => 4, 'z' => 5, 'yaw' => 90 }
  mit_umgebung('RUNE_PLAYTEST_START_X' => '1', 'RUNE_PLAYTEST_START_Z' => '2') do
    vorgabe = Playtest.start_override(projekt)
    vorgabe['x'] == 1.0 && vorgabe['z'] == 2.0 && vorgabe['yaw'] == 90 &&
      projekt['x'] == 4 && projekt['z'] == 5
  end
end
check('eine eigene Blickrichtung ersetzt die der Vorlage') do
  mit_umgebung('RUNE_PLAYTEST_START_X' => '1', 'RUNE_PLAYTEST_START_Z' => '2',
               'RUNE_PLAYTEST_YAW' => '180') do
    Playtest.start_override({ 'yaw' => 90 })['yaw'] == 180.0
  end
end
check('Blickrichtung allein ändert die Position nicht') do
  mit_umgebung('RUNE_PLAYTEST_YAW' => '180') do
    Playtest.start_override(nil).nil? && Playtest.yaw == 180.0
  end
end
check('ohne Projektvorgabe entsteht eine reine Positionsangabe') do
  mit_umgebung('RUNE_PLAYTEST_START_X' => '7', 'RUNE_PLAYTEST_START_Z' => '8') do
    Playtest.start_override(nil) == { 'x' => 7.0, 'z' => 8.0 }
  end
end

puts '== B8: Debug und Kampf-Test =='
check('Debug setzt $DEBUG für eigene Skripte') do
  vorher = $DEBUG
  begin
    $DEBUG = false
    mit_umgebung('RUNE_PLAYTEST_DEBUG' => '1') { Playtest.apply_debug! && $DEBUG == true }
  ensure
    $DEBUG = vorher
  end
end
check('ohne Debug bleibt $DEBUG unangetastet') do
  vorher = $DEBUG
  begin
    $DEBUG = false
    mit_umgebung({}) { !Playtest.apply_debug! && $DEBUG == false }
  ensure
    $DEBUG = vorher
  end
end
check('Kampf-Test startet die Truppe mit Flucht, ohne Niederlagezwang') do
  Battle.starts = []
  mit_umgebung('RUNE_PLAYTEST_BATTLE' => 'Slimes') do
    Playtest.start_battle! && Battle.starts.size == 1 &&
      Battle.starts.first[:troop] == 'Slimes' &&
      Battle.starts.first[:escape] == true && Battle.starts.first[:lose] == false
  end
end
check('ohne Kampf-Test wird kein Kampf gestartet') do
  Battle.starts = []
  mit_umgebung({}) { !Playtest.start_battle! && Battle.starts.empty? }
end
check('mit Game läuft der Kampf über Game.battle_start (XP-Szenenwechsel)') do
  Battle.starts = []
  aufrufe = []
  Game = Module.new unless defined?(Game)
  Game.define_singleton_method(:battle_start) do |troop, can_escape: true, can_lose: false|
    aufrufe << { troop: troop, escape: can_escape, lose: can_lose }
    true
  end
  begin
    mit_umgebung('RUNE_PLAYTEST_BATTLE' => '1') do
      Playtest.start_battle! && aufrufe.size == 1 && aufrufe.first[:troop] == '1' &&
        Battle.starts.empty?
    end
  ensure
    Game.singleton_class.send(:remove_method, :battle_start)
  end
end
check('reset! räumt alle Vorgaben ab') do
  mit_umgebung('RUNE_PLAYTEST_START_X' => '1', 'RUNE_PLAYTEST_START_Z' => '2',
               'RUNE_PLAYTEST_DEBUG' => '1', 'RUNE_PLAYTEST_BATTLE' => '1') do
    Playtest.reset!
    !Playtest.options? && Playtest.position.nil? && !Playtest.debug? && !Playtest.battle?
  end
end

# --- Verkabelung in main.rb -------------------------------------------------
# Die Optionen wirken nur, wenn sie an der richtigen Stelle gelesen bzw.
# angewandt werden. Ein Kampf-Test im Titelweg hätte keine Karte und keine
# Party; ein read_environment! hinter einer Verzweigung ließe die Variablen
# in der Umgebung stehen. Diese Verträge halten die Reihenfolge fest.
MAIN = File.read(File.join(ROOT, 'game', 'main.rb'), encoding: 'utf-8')

# Rumpf einer "def self.<name>"-Methode bis zur nächsten Definition auf
# derselben Einrückung (2 Leerzeichen innerhalb von module Game).
def main_methode(name)
  zeilen = MAIN.lines
  # (?![\w]) statt \b: ein Methodenname darf auf "!" enden, und nach "!"
  # findet \b keine Wortgrenze - der Rumpf wäre still leer und jeder
  # "steht nicht dort"-Vertrag trivial grün.
  start = zeilen.index { |z| z =~ /^  def self\.#{Regexp.escape(name)}(?![\w])/ }
  return nil if start.nil?
  rest = zeilen[(start + 1)..]
  ende = rest.index { |z| z =~ /^  (def |end\b)/ }
  (ende ? rest[0...ende] : rest).join
end

SETUP = main_methode('setup').to_s
START_GAME = main_methode('start_game').to_s
TITEL = main_methode('enter_title!').to_s

check('die geprüften Methodenrümpfe wurden gefunden (nicht leer)') do
  !SETUP.empty? && !START_GAME.empty? && !TITEL.empty? &&
    TITEL.downcase.include?('title')
end
check('main.rb liest die Vorgaben in Game.setup vor jeder Verzweigung') do
  pos = SETUP.index('Playtest.read_environment!')
  verzweigung = SETUP.index('if $project_root.nil?')
  !pos.nil? && !verzweigung.nil? && pos < verzweigung
end
check('main.rb wendet die Startposition in start_game auf den Projektstart an') do
  START_GAME.include?('project_start_for(map_id)') &&
    START_GAME.include?('Playtest.start_override(startvorgabe)') &&
    START_GAME.index('Playtest.start_override') < START_GAME.index('enter_map(map_id')
end
check('main.rb startet den Kampf-Test erst nach Scripts.run_startup') do
  kampf = START_GAME.index('Playtest.start_battle!')
  startup = START_GAME.index('Scripts.run_startup')
  !kampf.nil? && !startup.nil? && startup < kampf
end
check('der Kampf-Test steht nicht im Titelweg') do
  !TITEL.include?('Playtest.start_battle!') && !TITEL.include?('Playtest.start_override')
end
check('das Titelbild wird nur mit der Option genommen') do
  SETUP.include?('Playtest.title?') && SETUP.include?('enter_title!')
end
check('boot.rb lädt das Modul und backend.rb klassifiziert es') do
  File.read(File.join(ROOT, 'game', 'engine', 'boot.rb'), encoding: 'utf-8')
      .include?("require 'playtest'") &&
    File.read(File.join(ROOT, 'game', 'engine', 'backend.rb'), encoding: 'utf-8')
        .include?("'playtest'")
end

puts($fail.zero? ? 'PLAYTEST-TEST OK (0 Fehler)' : "PLAYTEST-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
