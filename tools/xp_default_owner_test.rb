#encoding: utf-8
# ============================================================================
#  Kopfloser Test: WEM gehören die XP-Defaultscripts?
#
#  XPBoot (RGSS.setup) lädt sie im richtigen Namensraum und hängt danach seine
#  Brücken an (Game_Map-Blankwerte, Figuren-/Helden-API, XPBattleBridge).
#  Scripts.run_startup darf sie NICHT ein zweites Mal evaluieren: ein neues
#  Projekt bekommt alle 90 Defaults in scripts.json, und ein zweiter Durchlauf
#  überschriebe XP::Scene_Battle#main der XPBattleBridge mit dem Original und
#  erzeugte doppelte XP::Game_*-Klassen. Genau das ist hier geprüft.
#
#     ruby -I game/engine tools/xp_default_owner_test.rb
#  Exit-Code 0 = alles grün.
# ============================================================================
require 'tmpdir'
require 'fileutils'
require 'json'

module Rune
  ROOT = File.expand_path('..', __dir__)
  module Log
    def self.info(_m) = nil
    def self.warn(_m) = nil
    def self.error(_m) = nil
  end
  module App
    BOXES = []
    def self.error_box(title, text) = (BOXES << [title, text])
  end
end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
%w[data state issues party weather fade interpreter scripts rgss xp_boot
   xp_manifest xp_interpreter xp_command_bridge xp_scenes graphics rgss_font].each { |m| require m }
load File.join(Rune::ROOT, 'tools', 'xp_scripts_import.rb')

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

puts '== XP-Defaults: XPBoot lädt, run_startup überschreibt nicht =='
RGSS.setup
check('XPBoot hat Defaults und Szenen geladen') { XPBoot.loaded? && XPBoot.scenes_loaded? }

XPBattleBridge.install!
bruecke_quelle = XP::Scene_Battle.instance_method(:main).source_location
check('Battle-Brücke sitzt in xp_scenes.rb') do
  bruecke_quelle && bruecke_quelle[0].to_s.end_with?('xp_scenes.rb')
end

tmp = Dir.mktmpdir('rune_xp_owner')
begin
  FileUtils.mkdir_p(File.join(tmp, 'maps'))
  File.write(File.join(tmp, 'system.json'), '{"name":"T","switches":{},"variables":{}}',
             encoding: 'UTF-8')
  # Wie ein neues Projekt: alle 90 Defaults, dazu ein eigenes Script.
  liste = XPScriptsImport.entries
  liste << { 'name' => 'eigenes_script', 'autoload' => true, 'code' => '$xp_owner_eigen = true' }
  File.write(File.join(tmp, 'scripts.json'), JSON.generate('scripts' => liste), encoding: 'UTF-8')
  $project_root = tmp
  Database.reset!
  Rune::App::BOXES.clear

  check('Projekt mit 90 Defaults geladen') { Scripts.load_project }
  check('run_startup läuft ohne Fehler durch die Defaults') do
    Scripts.run_startup && Scripts.errors.empty?
  end
  check('eigenes Projekt-Script lief') { $xp_owner_eigen == true }
  check('Battle-Brücke überlebt run_startup (nicht überschrieben)') do
    XP::Scene_Battle.instance_method(:main).source_location == bruecke_quelle
  end
  check('keine doppelten XP::Game_*-Klassen') do
    !XP.const_defined?(:Game_Map, false) && !XP.const_defined?(:Game_Player, false) &&
      Object.const_defined?(:Game_Map)
  end
  check('Game_Map-Brücke (Blankwerte) bleibt wirksam') do
    karte = Game_Map.new
    karte.autotile_names.size == 7 && karte.data.is_a?(Table)
  end
  check('Helden-API bleibt wirksam') do
    Party::Actor.new(id: 'h', name: 'H', klass: 'K', level: 1, max_hp: 10, max_mp: 5,
                     hp: 10, mp: 5, atk: 1, def: 1, spi: 1, agi: 1, exp: 0).maxhp == 10
  end
  check('089 Main ist erkannt, aber nicht im Eval-Durchlauf gelaufen') do
    Scripts.main_code? && $scene.nil?
  end

  # Custom-Code: ein Projekt überschreibt ein Default UND die Brücke. Seine
  # Fassung muss nach run_startup stehen (Defaults laden vor den Projekt-Scripts).
  liste_eigen = XPScriptsImport.entries
  liste_eigen << { 'name' => 'eigene_kampfszene', 'autoload' => true,
                   'code' => "XP::Scene_Battle.class_eval { def main = :vom_entwickler }\n" }
  File.write(File.join(tmp, 'scripts.json'), JSON.generate('scripts' => liste_eigen),
             encoding: 'UTF-8')
  Database.reset!
  Scripts.load_project
  Scripts.run_startup
  check('Entwickler-Override der Kampfszene gewinnt nach run_startup') do
    XP::Scene_Battle.new.main == :vom_entwickler
  end
ensure
  $project_root = nil
  FileUtils.rm_rf(tmp)
end

puts "XP-DEFAULT-OWNER: #{$fail} Fehler"
exit($fail.zero? ? 0 : 1)