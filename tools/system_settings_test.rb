#encoding: utf-8
# ============================================================================
#  B5: das F9-Register "System" wirkt im Spiel.
#     ruby -I game/engine tools/system_settings_test.rb
#
#  Prüft ohne Engine: die Lesart der sechs Felder (party, title_bgm,
#  battle_bgm, gameover_me, cursor_se, cancel_se), die XP-Altdaten
#  (AudioFile-Hash, party_members als Nummern) und die Startparty in Party.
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

module Rune
  ROOT = File.expand_path('..', __dir__)
  module Log
    def self.info(_m); end
    def self.warn(_m); end
    def self.error(_m); end
  end
end

HELDEN = [
  { 'id' => 'arik', 'name' => 'Arik', 'hp' => 120 },
  { 'id' => 'mira', 'name' => 'Mira', 'hp' => 80 },
  { 'id' => 'kael', 'name' => 'Kael', 'hp' => 90 }
].freeze

module Database
  @db = { 'actors' => HELDEN, 'system' => {} }
  class << self
    attr_accessor :db
    def database = @db
  end
end

require 'system_settings'
require 'party'

puts '== Tonfelder lesen =='
check('nackter Name (F9) und AudioFile-Hash (XP) gelten beide') do
  SystemSettings.audio('titel') == ['titel', 100.0, 100] &&
    SystemSettings.audio({ 'name' => 'titel', 'volume' => 60, 'pitch' => 120 }) ==
    ['titel', 60.0, 120]
end
check('leerer Name heißt nicht gepflegt') do
  SystemSettings.audio('').nil? && SystemSettings.audio('   ').nil? &&
    SystemSettings.audio({ 'name' => '' }).nil? && SystemSettings.audio(nil).nil?
end
check('Lautstärke und Pitch werden geklemmt') do
  SystemSettings.audio({ 'name' => 'x', 'volume' => 500, 'pitch' => 900 }) == ['x', 100.0, 150] &&
    SystemSettings.audio({ 'name' => 'x', 'volume' => -5, 'pitch' => 10 }) == ['x', 0.0, 50]
end
check('Musik startet bei 100 %, Klänge bei 80 %') do
  Database.db = { 'actors' => HELDEN,
                  'system' => { 'title_bgm' => 'titel', 'cursor_se' => 'cursor' } }
  SystemSettings.eintrag('title_bgm') == ['titel', 100.0, 100] &&
    SystemSettings.eintrag('cursor_se') == ['cursor', 80.0, 100]
end
check('Klang für Rune::Sound rechnet auf 0..1') do
  SystemSettings.klang('cursor_se') == ['cursor', 0.8] &&
    SystemSettings.klang('cancel_se').nil?
end
check('fehlendes oder kaputtes System-Register ist leer') do
  Database.db = { 'actors' => HELDEN }
  leer = SystemSettings.abschnitt.empty? && SystemSettings.eintrag('title_bgm').nil?
  Database.db = { 'actors' => HELDEN, 'system' => 'kaputt' }
  leer && SystemSettings.abschnitt.empty?
end
check('ein übergebener Datensatz schlägt die Datenbank') do
  Database.db = { 'actors' => HELDEN, 'system' => { 'title_bgm' => 'aus_db' } }
  SystemSettings.eintrag('title_bgm', { 'system' => { 'title_bgm' => 'direkt' } }) ==
    ['direkt', 100.0, 100]
end

puts '== Startparty =='
check('F9 nennt Helden beim Namen, die Reihenfolge bleibt') do
  db = { 'actors' => HELDEN, 'system' => { 'party' => %w[mira arik] } }
  SystemSettings.startparty(db) == %w[mira arik]
end
check('Namen sind unabhängig von der Schreibweise') do
  db = { 'actors' => HELDEN, 'system' => { 'party' => ['MIRA', 'Arik'] } }
  SystemSettings.startparty(db) == %w[mira arik]
end
check('XP-party_members zählt 1-basiert') do
  db = { 'actors' => HELDEN, 'system' => { 'party_members' => [2, 3] } }
  SystemSettings.startparty(db) == %w[mira kael]
end
check('Nummern in der F9-Liste gelten als XP-Nummern') do
  db = { 'actors' => HELDEN, 'system' => { 'party' => ['3', 'arik'] } }
  SystemSettings.startparty(db) == %w[kael arik]
end
check('unbekannte Einträge fallen weg, Doppelte zählen einmal') do
  db = { 'actors' => HELDEN, 'system' => { 'party' => ['arik', 'gibtsnicht', 'arik', '99'] } }
  SystemSettings.startparty(db) == ['arik']
end
check('leere Liste oder fehlendes Register heißt alle Helden') do
  SystemSettings.startparty({ 'actors' => HELDEN, 'system' => { 'party' => [] } }) == [] &&
    SystemSettings.startparty({ 'actors' => HELDEN }) == [] &&
    SystemSettings.startparty(nil) == [] &&
    SystemSettings.startparty({ 'actors' => [] }) == []
end

puts '== Party übernimmt die Startparty =='
check('Party.setup wählt die gepflegten Mitglieder in Reihenfolge') do
  Party.setup({ 'actors' => HELDEN, 'system' => { 'party' => %w[kael arik] } })
  Party.actors.map(&:id) == %w[kael arik] && !Party.held('mira').nil?
end
check('XP-Nummern wählen dieselben Mitglieder') do
  Party.setup({ 'actors' => HELDEN, 'system' => { 'party_members' => [2] } })
  Party.actors.map(&:id) == ['mira']
end
check('ohne Pflege bleibt die ganze Gruppe') do
  Party.setup({ 'actors' => HELDEN })
  Party.actors.map(&:id) == %w[arik mira kael]
end
check('eine Liste ohne Treffer lässt niemanden allein') do
  Party.setup({ 'actors' => HELDEN, 'system' => { 'party' => ['niemand'] } })
  Party.actors.size == 3
end
check('Helden außerhalb der Startparty bleiben im Katalog') do
  Party.setup({ 'actors' => HELDEN, 'system' => { 'party' => ['arik'] } })
  Party.actors.map(&:id) == ['arik'] && Party.find('mira').nil? &&
    !Party.held('mira').nil? && !Party.held('kael').nil?
end

puts '== Musik und Klang ausspielen =='
check('ohne Ton-Schicht passiert nichts') do
  Database.db = { 'actors' => HELDEN, 'system' => { 'title_bgm' => 'titel' } }
  SystemSettings.bgm('title_bgm') == false && SystemSettings.me('gameover_me') == false
end

module Audio
  LETZTE = []
  def self.bgm_play(*a) = LETZTE.replace([:bgm] + a)
  def self.me_play(*a) = LETZTE.replace([:me] + a)
end

check('Titelmusik geht an Audio.bgm_play') do
  Database.db = { 'actors' => HELDEN,
                  'system' => { 'title_bgm' => { 'name' => 'titel', 'volume' => 70, 'pitch' => 110 } } }
  SystemSettings.bgm('title_bgm') && Audio::LETZTE == [:bgm, 'titel', 70.0, 110]
end
check('Game-Over-Klang geht an Audio.me_play') do
  Database.db = { 'actors' => HELDEN, 'system' => { 'gameover_me' => 'ende' } }
  SystemSettings.me('gameover_me') && Audio::LETZTE == [:me, 'ende', 100.0, 100]
end
check('nicht gepflegte Musik startet nichts') do
  Audio::LETZTE.replace([:unveraendert])
  Database.db = { 'actors' => HELDEN, 'system' => { 'battle_bgm' => '' } }
  SystemSettings.bgm('battle_bgm') == false && Audio::LETZTE == [:unveraendert]
end

puts($fail.zero? ? 'SYSTEM-SETTINGS-TEST OK (0 Fehler)' : "SYSTEM-SETTINGS-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
