#encoding: utf-8
# ============================================================================
#  Kopfloser Test: die XP-Oberfläche ist übersetzbar ($data_system.words).
#
#  XP hatte einen Teil der Beschriftungen fest in den Defaultscripts ("New
#  Game", "Play Time", "Buy", "number in possession"...). Sie sind jetzt Daten:
#  die Defaults lesen $data_system.words, und database.json -> system.words
#  überschreibt sie. Geprüft wird
#
#    * die Vorgaben (deutsch) und dass jedes Feld überschreibbar ist,
#    * dass die Fenster den Wortschatz WIRKLICH zeichnen (draw_text mitlesen),
#    * dass eine Übersetzung aus den Daten in den Fenstern ankommt,
#    * dass keine englische UI-Beschriftung mehr fest verdrahtet ist,
#    * dass das Auffrischen der mitgelieferten Defaults Projekt-Code bewahrt.
#
#     ruby -I game/engine tools/xp_words_test.rb
#  Exit-Code 0 = alles grün.
# ============================================================================
module Rune
  ROOT = File.expand_path('..', __dir__)
  module Log
    def self.info(_m) = nil
    def self.warn(_m) = nil
    def self.error(_m) = nil
  end
end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
%w[data state issues party shop name_input combat operands weather fade interpreter
   scripts rgss xp_boot xp_manifest xp_interpreter xp_command_bridge xp_scenes
   graphics rgss_font].each { |m| require m }

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError, ScriptError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message.to_s[0, 160].gsub(/\\x[0-9A-F]{2}/, '')})"
  $fail += 1
end

RGSS.setup
Database.reset!
Party.setup(Database.database)
RGSS.load_data_globals

TEXTE = []
module TextRecorder
  def draw_text(*args)
    TEXTE << (args[0].is_a?(Rect) ? args[1] : args[4]).to_s
    super
  end
end
Bitmap.prepend(TextRecorder)

def gezeichnet
  TEXTE.clear
  f = yield
  f.refresh if f.respond_to?(:refresh)
  TEXTE.dup
end

HELD = $game_party.actors.first

puts '== Wortschatz: Vorgaben und Überschreibbarkeit =='
XP_FELDER = %i[gold hp sp str dex agi int atk pdef mdef weapon armor1 armor2
               armor3 armor4 attack skill guard item equip].freeze
R3_FELDER = %i[level exp next_exp equipment playtime steps buy sell exit_shop
               possession fight escape miss new_game continue_game shutdown
               save status end_game cancel to_title].freeze
check('die 20 XP-Felder sind vorhanden') do
  XP_FELDER.all? { |f| $data_system.words.respond_to?(f) }
end
check('die Rune3D-Erweiterung deckt die früher festen Beschriftungen ab') do
  R3_FELDER.all? { |f| $data_system.words.respond_to?(f) }
end
check('Vorgaben sind deutsch (nicht die englischen Originale)') do
  w = $data_system.words
  w.new_game == 'Neues Spiel' && w.playtime == 'Spielzeit' && w.buy == 'Kaufen' &&
    w.possession == 'Im Besitz' && w.steps == 'Schritte'
end
check('jedes Feld ist einzeln überschreibbar') do
  w = $data_system.words
  vorher = w.playtime
  w.playtime = 'Dauer'
  ok = gezeichnet { XP::Window_PlayTime.new }.include?('Dauer')
  w.playtime = vorher
  ok
end

puts '== Die Fenster zeichnen den Wortschatz =='
check('Window_PlayTime/Steps nutzen words statt festem Text') do
  gezeichnet { XP::Window_PlayTime.new }.include?($data_system.words.playtime) &&
    gezeichnet { XP::Window_Steps.new }.include?($data_system.words.steps)
end
check('Window_Status nutzt words für EXP/Nächste/Ausrüstung') do
  t = gezeichnet { XP::Window_Status.new(HELD) }
  t.include?($data_system.words.exp) && t.include?($data_system.words.next_exp) &&
    t.include?($data_system.words.equipment)
end
check('Window_ShopStatus nutzt words für den Besitz') do
  w = XP::Window_ShopStatus.new
  w.item = $data_items.compact.first
  gezeichnet { w }.include?($data_system.words.possession)
end
check('Window_ShopCommand nutzt words (Kaufen/Verkaufen/Verlassen)') do
  t = gezeichnet { XP::Window_ShopCommand.new }
  [$data_system.words.buy, $data_system.words.sell,
   $data_system.words.exit_shop].all? { |w| t.include?(w) }
end
check('Window_PartyCommand nutzt words (Kämpfen/Flucht)') do
  t = gezeichnet { XP::Window_PartyCommand.new }
  t.include?($data_system.words.fight) && t.include?($data_system.words.escape)
end
check('Window_Base zeichnet den Level-Namen aus words') do
  f = XP::Window_Status.new(HELD)
  gezeichnet { f }.include?($data_system.words.level)
end

puts '== Eine Übersetzung aus den Daten kommt in den Fenstern an =='
check('system.words aus database.json überschreibt die Vorgaben') do
  db = Database.database.merge('system' => { 'words' => {
    'playtime' => 'Temps de jeu', 'buy' => 'Acheter',
    'new_game' => 'Nouvelle partie' } })
  daten = RPG.from_database(db, {})[:data]
  daten[:system].words.playtime == 'Temps de jeu' &&
    daten[:system].words.buy == 'Acheter' &&
    daten[:system].words.new_game == 'Nouvelle partie' &&
    # nicht genannte Felder behalten die Vorgabe
    daten[:system].words.steps == 'Schritte'
end
check('die Fenster folgen der geladenen Übersetzung') do
  vorher = $data_system
  begin
    db = Database.database.merge('system' => { 'words' => {
      'playtime' => 'Temps de jeu', 'steps' => 'Pas' } })
    $data_system = RPG.from_database(db, {})[:data][:system]
    gezeichnet { XP::Window_PlayTime.new }.include?('Temps de jeu') &&
      gezeichnet { XP::Window_Steps.new }.include?('Pas')
  ensure
    $data_system = vorher
  end
end

puts '== Keine englische UI-Beschriftung mehr fest verdrahtet =='
VERBOTEN = ['"New Game"', '"Continue"', '"Shutdown"', '"Play Time"', '"Step Count"',
            '"Buy"', '"Sell"', '"Exit"', '"number in possession"', '"Fight"',
            '"Escape"', '"To Title"', '"Cancel"', '"End Game"', '"Save"',
            '"Status"', '"equipment"', '"NEXT"', '"Lv"'].freeze
check('die Defaults enthalten keine festen UI-Beschriftungen mehr') do
  gefunden = []
  Dir[File.join(Rune::ROOT, 'XP-Defaultscript', '*.rb')].sort.each do |f|
    File.readlines(f, encoding: 'UTF-8').each_with_index do |zeile, i|
      next if zeile.strip.start_with?('#')

      VERBOTEN.each { |v| gefunden << "#{File.basename(f)}:#{i + 1} #{v}" if zeile.include?(v) }
    end
  end
  puts "       noch fest: #{gefunden.first(6).join(', ')}" unless gefunden.empty?
  gefunden.empty?
end
check('die mitgelieferte scripts.json trägt den lokalisierten Stand') do
  require 'json'
  pfad = File.join(Rune::ROOT, 'game', 'data', 'scripts.json')
  doc = JSON.parse(File.read(pfad, encoding: 'UTF-8'))
  eintrag = doc['scripts'].find { |h| h['xp_default'] == '034' }
  eintrag && eintrag['code'].include?('$data_system.words.playtime')
end

puts '== Auffrischen bewahrt Projekt-Code (Ship != Import) =='
load File.join(Rune::ROOT, 'tools', 'xp_defaults_ship.rb')
check('Ship frischt geänderte Defaults auf und bewahrt Projekt-Scripts + Main') do
  eigener_main = { 'name' => '089 - Main', 'xp_default' => '089',
                   'autoload' => false, 'code' => "# mein Einstieg\n" }
  doc = { 'scripts' => [{ 'name' => '034 - Window_PlayTime', 'xp_default' => '034',
                          'autoload' => true, 'code' => 'alter Stand' },
                        { 'name' => 'eigenes', 'autoload' => true, 'code' => '1' },
                        eigener_main] }
  neu, meldung = XPScriptsShip.merge(doc)
  playtime = neu['scripts'].find { |h| h['xp_default'] == '034' }
  neu['scripts'].size == 91 && playtime['code'].include?('$data_system.words.playtime') &&
    neu['scripts'][-2]['name'] == 'eigenes' &&
    neu['scripts'].last['code'] == "# mein Einstieg\n" &&
    meldung.include?('1 Defaults aufgefrischt')
end
check('Ship ist idempotent (zweiter Lauf ändert nichts)') do
  doc = { 'scripts' => XPScriptsImport.entries }
  neu, meldung = XPScriptsShip.merge(doc)
  neu.nil? && meldung.include?('kanonischen Stand')
end
check('Import bleibt Custom-Code-sicher (überschreibt weiterhin nichts)') do
  eigener_code = "# meine Fassung\n"
  doc = { 'scripts' => [{ 'name' => '034 - Window_PlayTime', 'xp_default' => '034',
                          'autoload' => true, 'code' => eigener_code }] }
  neu, = XPScriptsImport.merge(doc)
  neu['scripts'].find { |h| h['xp_default'] == '034' }['code'] == eigener_code
end

puts "XP-WORDS: #{$fail} Fehler"
exit($fail.zero? ? 0 : 1)