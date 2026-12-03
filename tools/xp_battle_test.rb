#encoding: utf-8
# ============================================================================
#  Kopfloser Test für S7/S8: Kampf-Verzahnung zwischen XP::Scene_Map und der
#  Engine. Eine Seite verarbeitet, die andere liest nur:
#
#    * Die Engine simuliert/zeichnet den Kampf genau einmal (Battle).
#    * XP::Scene_Battle besitzt den Szenen-Lebenszyklus: der Szenenwechsel
#      beendet die Kartenschleife (`break if $scene != self`), danach geht es
#      zurück auf die Karte - wie in XP über 089 - Main.
#    * Custom-Code (Projekt-Overrides/Unterklassen) gewinnt gegen die Brücke.
#
#     ruby -I game/engine tools/xp_battle_test.rb
#  Exit-Code 0 = alles grün.
#
#  Wie tools/xp_ui_test.rb: main.rb wird OHNE Kaltstart geladen (Game.setup am
#  Dateiende entfernt), die XP-Szenen sind leichte Attrappen. Die echten
#  XP-Szenen brauchen eine Grafik-Schicht und sprengen kopflos das Stacklimit.
# ============================================================================

module Rune
  ROOT = File.expand_path('..', __dir__)
  module Log
    def self.info(_m); end
    def self.warn(_m); end
    def self.error(_m); end
  end
  module Gfx
    def self.box(*a); end
    def self.rect(*a); end
    def self.text(*a); end
    def self.clear_color=(_c); end
  end
  module Input
    def self.captured? = false
    def self.pressed?(_k) = false
  end
  module Window
    def self.width = 640
    def self.height = 480
  end
end

%w[Sounds TempActions Shop NameInput ScreenFx ImageLoader Pictures Tilesets].each do |m|
  Object.const_set(m, Module.new) unless Object.const_defined?(m)
end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
require 'vec3'
require 'node'
require 'scene'
require 'pick'

quelle = File.read(File.join(Rune::ROOT, 'game', 'main.rb'), encoding: 'utf-8')
quelle = quelle.sub(/^Sounds\.register_all.*$/, '# (Test: Sounds.register_all entfernt)')
quelle = quelle.rstrip
raise 'main.rb endet nicht mehr auf Game.setup - Test anpassen' unless quelle.end_with?('Game.setup')
quelle = quelle[0...-('Game.setup'.length)] + "# (Test: Game.setup entfernt)\n"
TOPLEVEL_BINDING.eval(quelle, 'game/main.rb', 1)

# Echte Brücke laden (xp_scenes.rb definiert nur Module, ohne Seiteneffekte).
require 'xp_scenes'

# ---- Attrappen: XP-Modus, Kampf, RGSS-Takt ---------------------------------
module XPBoot
  @loaded = true
  def self.scenes_loaded? = @loaded
  def self.scenes_loaded=(v)
    @loaded = v
  end
end

module Scripts
  @active = true
  @running = false
  class << self
    def main_active? = @active
    def main_running? = @running
    def main_code? = true

    def main_active=(v)
      @active = v
    end

    def main_running=(v)
      @running = v
    end
  end
end

module XP
  class Scene_Map; end
end

class Scene_Map; end          # Engine-Fallback
class Scene_Selectable; end

module Battle
  @active = false
  @result = nil
  @starts = []
  class << self
    attr_accessor :result
    attr_reader :starts
    def active? = @active
    def active=(v)
      @active = v
    end

    def start(troop, can_escape: true, can_lose: false)
      @starts << [troop, can_escape, can_lose]
      @active = true
      true
    end

    def reset!
      @active = false
      @result = nil
      @starts = []
    end
  end
end

module Graphics
  @frame_count = 0
  @updates = 0
  class << self
    attr_accessor :frame_count
    attr_reader :updates
    def frame_rate = 40
    def update
      @updates += 1
    end

    def reset_updates!
      @updates = 0
    end
  end
end

module Input
  def self.update; end
end

class FakeTemp
  attr_accessor :battle_troop_id, :battle_can_escape, :battle_can_lose,
                :battle_proc, :gameover, :to_title, :in_battle
  def initialize
    @battle_can_escape = true
    @battle_can_lose = false
    @gameover = false
    @to_title = false
  end
end

$game_temp = FakeTemp.new

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

puts '== S8: XP-Kampfszene auf dem 3D-Kampf der Engine =='
check('install! ohne XP::Scene_Battle ist ein No-Op (Fallback)') do
  XPBattleBridge.install! == false
end

# Jetzt die Kampfszene bereitstellen und die Brücke installieren.
module XP
  class Scene_Battle; end
end
check('install! hängt main an XP::Scene_Battle') { XPBattleBridge.install! == true }

check('Kampfszene ohne Kampf kehrt sofort zur Karte zurück') do
  Battle.reset!
  $game_temp = FakeTemp.new
  $scene = XP::Scene_Battle.new
  $scene.main
  $scene.is_a?(XP::Scene_Map)
end

check('XP-Flags starten den Engine-Kampf (Truppe/Flucht/Verlieren)') do
  Battle.reset!
  $game_temp = FakeTemp.new
  $game_temp.battle_troop_id = 'waldweg'
  $game_temp.battle_can_escape = false
  $game_temp.battle_can_lose = true
  XPBattleBridge.kampf_starten(XP::Scene_Battle.new)
  Battle.starts == [['waldweg', false, true]]
end

check('laufender Kampf wird nicht neu gestartet (ein Kampf)') do
  Battle.reset!
  Battle.active = true
  $game_temp.battle_troop_id = 'waldweg'
  vorher = Battle.starts.dup
  XPBattleBridge.kampf_starten(XP::Scene_Battle.new) == false && Battle.starts == vorher
end

check('ohne Truppe kein Kampfstart') do
  Battle.reset!
  $game_temp = FakeTemp.new
  XPBattleBridge.kampf_starten(XP::Scene_Battle.new) == false && Battle.starts.empty?
end

check('Kampfszene wartet in Frames, ohne den Kampf selbst zu fahren') do
  Battle.reset!
  Battle.active = true
  szene = XP::Scene_Battle.new
  $scene = szene
  Graphics.reset_updates!
  Scripts.main_running = false   # kopflos: kein Fiber-Yield möglich
  XPBattleBridge.kampf_abwarten(szene)
  Graphics.updates == 1 && Battle.starts.empty?
end

check('Szenenwechsel während des Kampfes beendet die Warteschleife') do
  Battle.reset!
  Battle.active = true
  szene = XP::Scene_Battle.new
  $scene = szene
  Graphics.reset_updates!
  Scripts.main_running = true
  $scene = XP::Scene_Map.new    # Custom-Code/Engine hat gewechselt
  XPBattleBridge.kampf_abwarten(szene)
  Graphics.updates.zero?
end

%i[sieg flucht niederlage].zip([0, 1, 2]).each do |ergebnis, code|
  check("battle_proc erhält XP-Code #{code} für #{ergebnis}") do
    Battle.reset!
    Battle.result = ergebnis
    $game_temp = FakeTemp.new
    erhalten = nil
    $game_temp.battle_proc = ->(r) { erhalten = r }
    szene = XP::Scene_Battle.new
    $scene = szene
    XPBattleBridge.kampf_beenden(szene)
    erhalten == code && $game_temp.battle_proc.nil? && $scene.is_a?(XP::Scene_Map)
  end
end

check('battle_proc wird vor dem Aufruf gelöscht (kein Doppelaufruf)') do
  Battle.reset!
  Battle.result = :sieg
  $game_temp = FakeTemp.new
  aufrufe = 0
  $game_temp.battle_proc = lambda do |_r|
    aufrufe += 1
    raise 'Nutzercode-Fehler'
  end
  szene = XP::Scene_Battle.new
  $scene = szene
  begin
    XPBattleBridge.proc_nach_kampf(:sieg)
  rescue RuntimeError
    # Fehler im Nutzercode darf den Proc nicht erneut auslösen
  end
  aufrufe == 1 && $game_temp.battle_proc.nil?
end

check('fremde Szene bleibt unangetastet (Custom-Code hat gewechselt)') do
  Battle.reset!
  andere = XP::Scene_Map.new
  $scene = andere
  XPBattleBridge.kampf_beenden(XP::Scene_Battle.new) == false && $scene.equal?(andere)
end

puts '== S8: Karten-Anhalten über den XP-Szenenwechsel =='
check('battle_start wechselt die XP-Karte auf die Kampfszene') do
  Battle.reset!
  Scripts.main_active = true
  $scene = XP::Scene_Map.new
  Game.battle_start('waldweg')
  Battle.active? && $scene.is_a?(XP::Scene_Battle)
end

check('ohne XP-Karte bleibt $scene unberührt (Engine-Fallback)') do
  Battle.reset!
  $scene = Scene_Map.new
  Game.battle_start('waldweg')
  Battle.active? && $scene.is_a?(Scene_Map)
end

check('Engine-Karte wird nicht deferralisiert, wenn der Fiber tot ist') do
  Battle.reset!
  Scripts.main_active = false
  $scene = XP::Scene_Map.new
  Game.kampf_szene_uebernehmen! == false && $scene.is_a?(XP::Scene_Map)
ensure
  Scripts.main_active = true
end

puts '== S7: Default-Karte aus den XP-Defaultscripts =='
check('neue_karten_szene ist XP::Scene_Map, wenn der XP-Fiber treibt') do
  Scripts.main_active = true
  Game.neue_karten_szene.is_a?(XP::Scene_Map)
end

check('neue_karten_szene ist XP auch vor dem Fiber-Start (Kaltstart)') do
  # Game.setup baut die Karte, BEVOR start_main den Fiber startet: für die
  # Klassenwahl zählt die Quelle (Szenen geladen + 089 vorhanden).
  Scripts.main_active = false
  ok = Game.neue_karten_szene.is_a?(XP::Scene_Map)
  Scripts.main_active = true
  ok
end

check('neue_karten_szene fällt ohne XP-Quelle auf die Engine-Karte zurück') do
  XPBoot.scenes_loaded = false
  ok = Game.neue_karten_szene.is_a?(Scene_Map)
  XPBoot.scenes_loaded = true
  ok
end

check('toter Fiber: Engine-Karte übernimmt die unfahrbare XP-Szene') do
  Scripts.main_active = false
  $scene = XP::Scene_Map.new
  ok = Game.xp_szene_fallback! && $scene.is_a?(Scene_Map)
  Scripts.main_active = true
  ok
end

check('lebender Fiber: XP-Szene bleibt unangetastet') do
  Scripts.main_active = true
  stehend = XP::Scene_Map.new
  $scene = stehend
  Game.xp_szene_fallback! == false && $scene.equal?(stehend)
end

check('ensure_main_scene! setzt die XP-Karte nur wenn $scene nil ist') do
  Scripts.main_active = true
  Game.instance_variable_set(:@mode, :game)
  $scene = nil
  Game.ensure_main_scene!
  $scene.is_a?(XP::Scene_Map)
end

check('ensure_main_scene! überschreibt keine stehende Szene') do
  stehend = XP::Scene_Map.new
  $scene = stehend
  Game.ensure_main_scene! == false && $scene.equal?(stehend)
end

puts '== S8: Custom-Code gewinnt gegen die Brücke =='
check('Projekt-Override von Scene_Battle#main gewinnt') do
  XP::Scene_Battle.class_eval { def main = :eigener_kampf }
  XP::Scene_Battle.new.main == :eigener_kampf
end

check('Unterklasse erbt den Override des Entwicklers') do
  eigene = Class.new(XP::Scene_Battle)
  eigene.new.main == :eigener_kampf
end

check('nach erneuter Installation greift die Brücke wieder') do
  XPBattleBridge.install!
  Battle.reset!
  $game_temp = FakeTemp.new
  $scene = XP::Scene_Battle.new
  $scene.main
  $scene.is_a?(XP::Scene_Map)
end

check('Unterklasse ohne eigenen Code nutzt die Brücke (Vererbung)') do
  Battle.reset!
  $game_temp = FakeTemp.new
  eigene = Class.new(XP::Scene_Battle)
  szene = eigene.new
  $scene = szene
  szene.main
  $scene.is_a?(XP::Scene_Map)
end

puts '== S7: ein Karten-Interpreter, pro Frame einmal gedreht =='
require 'interpreter'

# @wait_left ist die observable Uhr: update zieht dt davon ab. So ist sichtbar,
# ob ein Aufruf wirklich gedreht hat - ohne eine ganze Eventliste aufzubauen.
def warte_stand(i)
  i.instance_variable_get(:@wait_left).to_f
end

check('Engine-Aufruf mit dt dreht immer (unveränderte Semantik)') do
  i = Interpreter.new
  Graphics.frame_count = 100
  i.instance_variable_set(:@wait_left, 1.0)
  i.update(0.5)
  i.update(0.25)   # gleicher Frame, aber mit dt: dreht wie bisher
  (warte_stand(i) - 0.25).abs < 1e-9
end

check('XP-Aufruf ohne dt ist im selben Frame idempotent') do
  i = Interpreter.new
  Graphics.frame_count = 100
  i.instance_variable_set(:@wait_left, 1.0)
  i.update(0.5)          # Engine fährt Frame 100
  stand = warte_stand(i)
  i.update               # XP::Scene_Map#update im selben Frame
  i.update               # und ein zweites Mal
  (warte_stand(i) - stand).abs < 1e-9
end

check('XP-Aufruf ohne dt dreht im nächsten Frame genau einmal') do
  i = Interpreter.new
  Graphics.frame_count = 100
  i.instance_variable_set(:@wait_left, 1.0)
  i.update(0.5)
  Graphics.frame_count = 101
  i.update
  stand = warte_stand(i)
  i.update               # gleicher Frame: kein zweites Drehen
  naechster = warte_stand(i)
  (stand - (0.5 - 1.0 / 40.0)).abs < 1e-9 && (naechster - stand).abs < 1e-9
end

check('XP-Aufruf dreht, wenn die Engine den Frame nicht gefahren hat') do
  i = Interpreter.new
  Graphics.frame_count = 200
  i.instance_variable_set(:@wait_left, 1.0)
  i.update               # Engine war z.B. im Menü: XP dreht selbst
  (warte_stand(i) - (1.0 - 1.0 / 40.0)).abs < 1e-9
end

# --- Laden/Namenseingabe: wem gehoert die Oberflaeche? ---------------------
# shop_modal?/name_modal? entscheiden, ob die Engine ihren Dialog zeichnet.
# Steht eine XP-Szene aus dem Script-Editor, gehoert ihr der Frame - sonst
# kaeme der Engine-Dialog neben die XP-Szene.
module XP
  class Scene_Shop; end
  class Scene_Name; end
end
# Shop/NameInput sind hier Attrappen: nur active? zaehlt fuer die Modal-Frage.
module Shop
  @offen = false
  class << self
    attr_accessor :offen
    def active? = @offen
  end
end
module NameInput
  @offen = false
  class << self
    attr_accessor :offen
    def active? = @offen
  end
end
puts '== Laden/Namenseingabe: XP-Szene besitzt die Oberflaeche =='
check('shop_modal? ist aus, solange kein Laden offen ist') do
  Shop.offen = false
  Game.shop_modal? == false
end
check('shop_modal? ist an, wenn die Engine den Laden zeigt') do
  Shop.offen = true
  $scene = nil
  Game.shop_modal? == true
end
check('shop_modal? ist aus, wenn XP::Scene_Shop die Oberflaeche hat') do
  Shop.offen = true
  $scene = XP::Scene_Shop.new
  Game.shop_modal? == false
end
check('name_modal? ist aus, wenn XP::Scene_Name die Oberflaeche hat') do
  NameInput.offen = true
  $scene = XP::Scene_Name.new
  Game.name_modal? == false
end
check('name_modal? ist an, wenn die Engine die Namenseingabe zeigt') do
  NameInput.offen = true
  $scene = nil
  Game.name_modal? == true
end
check('Engine-Szene behaelt die Oberflaeche (Fallback unveraendert)') do
  Shop.offen = true
  $scene = Object.new
  Game.shop_modal? == true
end
Shop.offen = false
NameInput.offen = false

puts "XP-BATTLE: #{$fail} Fehler"
exit($fail.zero? ? 0 : 1)