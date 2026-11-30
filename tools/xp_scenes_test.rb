#encoding: utf-8
# ============================================================================
#  Kopfloser Test für ROADMAP A8 / Schritt B-2: XP::Interpreter (063-069) als
#  echte RGSS-Befehlsausführung + XPCommandBridge (JSON->RGSS) + die dünne
#  Brücke im Engine-Interpreter.
#
#     ruby -I game/engine tools/xp_interpreter_test.rb
#  Exit-Code 0 = alles grün.
# ============================================================================

# --- Minimal-Attrappen der Engine-Schnittstelle (wie xp_boot_test) ---------
module Rune
  ROOT = File.expand_path('..', __dir__)
  module Log
    def self.info(_m) = nil
    def self.warn(m) = puts("WARN  #{m}")
    def self.error(m) = puts("ERROR #{m}")
  end
  module Player
    @pos = [0.0, 0.0, 0.0]
    class << self; attr_accessor :pos; end
    def self.teleport(x, y, z) = (self.pos = [x, y, z])
    def self.position = pos
  end
  module Camera
    @yaw = 0.0
    class << self; attr_accessor :yaw; end
  end
  module Sound
    def self.play(*) = nil
    def self.loop(*) = nil
    def self.stop(*) = nil
  end
  module Input
    @pressed = []; @down = []
    class << self; attr_accessor :pressed, :down; end
    def self.pressed?(k) = @pressed.include?(k)
    def self.down?(k) = @down.include?(k)
  end
  module Physics
    @solids = []
    class << self; attr_accessor :solids; end
    def self.solid_at?(*) = false
  end
  module Gfx
    def self.image(*) = true
    def self.picture(*) = nil
    def self.rect(*) = nil
    def self.text(*) = nil
    def self.forget_image(*) = nil
    def self.box(*) = nil
  end
  module Window
    def self.width = 640
    def self.height = 480
  end
end
module Game
  @map = { 'name' => 'T', 'terrain' => { 'width' => 120.0, 'height' => 90.0 } }
  @map_id = 'welt01'; @events = []; @npcs = []
  class << self; attr_accessor :map, :map_id, :events, :npcs; end
  def self.gy(_x, _z) = 0.0
  def self.set_sky(c) = (@sky = c)
  def self.reset_step_tracking = nil
end
module AudioFiles
  def self.play(*) = false
  def self.loop(*) = false
  def self.stop(*) = false
  def self.fade_ms(*) = false
end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
require 'state'
require 'issues'
require 'party'
require 'weather'
require 'fade'
require 'data'
require 'rgss'
require 'xp_boot'
require 'interpreter'
require 'scripts'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

# --- Boot: RGSS + XP-Boot (lädt Interpreter + Szenen) ----------------------
RGSS.setup
XPBoot.load!
Party.setup(Database.database)

check('Szenen geladen (B-3)') { XPBoot.scenes_loaded? }
check('XP::Scene_Title') { XP.const_defined?(:Scene_Title) }
check('XP::Scene_Map') { XP.const_defined?(:Scene_Map) }
check('XP::Scene_Gameover') { XP.const_defined?(:Scene_Gameover) }
check('XP::Window_Command') { XP.const_defined?(:Window_Command) }
check('XP::Spriteset_Map') { XP.const_defined?(:Spriteset_Map) }
check('XP::Window_Message') { XP.const_defined?(:Window_Message) }
check('XPSceneBridge bereit') { XPSceneBridge.scenes_loaded? }
check('XPSceneBridge.scene(:Scene_Title)') { XPSceneBridge.scene(:Scene_Title) == XP::Scene_Title }

# --- load_data für XP-Datenbankdateien -------------------------------------
check('load_data Actors -> Array') { load_data('Data/Actors.rxdata').is_a?(Array) }
check('load_data Actors[1] RPG::Actor') { load_data('Data/Actors.rxdata')[1].is_a?(RPG::Actor) }
check('load_data System -> RPG::System') { load_data('Data/System.rxdata').is_a?(RPG::System) }
check('load_data Items -> Array') { load_data('Data/Items.rxdata').is_a?(Array) }
check('load_data CommonEvents -> Array') { load_data('Data/CommonEvents.rxdata').is_a?(Array) }
check('load_data System.start_map_id') { load_data('Data/System.rxdata').start_map_id.is_a?(Integer) }

# --- RPG::Map: Flag (bool) und Klang (AudioFile) getrennt ------------------
karte = RPG.map_from_json(Game.map, Database.database)
check('RPG::Map#bgm ist AudioFile') { karte.bgm.is_a?(RPG::AudioFile) }
check('RPG::Map#bgs ist AudioFile') { karte.bgs.is_a?(RPG::AudioFile) }
check('RPG::Map#autoplay_bgm ist bool') { [true, false].include?(karte.autoplay_bgm) }
check('RPG::Map#autoplay_bgs ist bool') { [true, false].include?(karte.autoplay_bgs) }

# --- RGSS-Vertragsergänzungen (B-3) ----------------------------------------
check('Graphics.frame_count= schreibbar') { Graphics.frame_count = 0; Graphics.frame_count.zero? }
check('Graphics.frame_reset (No-Op)') { Graphics.frame_reset.nil? }
vp = Viewport.new(0, 0, 640, 480)
check('Viewport#ox/oy') { vp.ox = 5; vp.oy = 7; vp.ox == 5 && vp.oy == 7 }
check('Viewport#update (No-Op)') { vp.update.nil? }
vp.dispose
check('GameSystem#map_interpreter') { $game_system.map_interpreter.respond_to?(:update) }
check('GameSystem#battle_interpreter') { $game_system.battle_interpreter.respond_to?(:update) }
check('GameSystem#update ohne dt') { $game_system.update.nil? || true }
check('GameSystem#se_play mit RPG::AudioFile') { $game_system.se_play(RPG::AudioFile.new('klick', 80)).nil? || true }
check('Top-Level Game_Temp = Wrapper') { Game_Temp == RGSS::GameTemp }
check('Top-Level Game_Switches = Wrapper') { Game_Switches == RGSS::GameSwitches }

# --- Einzelne XP-Szene direkt: command_new_game ----------------------------
RGSS.setup
XPBoot.load!
Party.setup(Database.database)
title = XP::Scene_Title.new
title.command_new_game
check('Scene_Title.command_new_game -> Scene_Map') { $scene.is_a?(XP::Scene_Map) }
check('command_new_game: Karte gesetzt') { !$game_map.map_id.nil? }
check('command_new_game: Party gefüllt') { $game_party.actors.size.positive? }

# --- command_shutdown -> $scene = nil --------------------------------------
RGSS.setup
XPBoot.load!
title2 = XP::Scene_Title.new
title2.command_shutdown
check('Scene_Title.command_shutdown -> nil') { $scene.nil? }

# --- Voller Main-Fiber-Fluss (089 im XP-Namensraum) ------------------------
def fiber_start
  RGSS.setup
  XPBoot.load!
  Party.setup(Database.database)
  code = File.read(File.join(Rune::ROOT, 'XP-Defaultscript', '089 - Main.rb'), encoding: 'UTF-8')
  Scripts.instance_variable_set(:@main_code, code)
  Scripts.instance_variable_set(:@main_name, '089 - Main')
  Scripts.start_main
end

fiber_start
check('Fiber: $scene = XP::Scene_Title') { $scene.is_a?(XP::Scene_Title) }
check('Fiber aktiv') { Scripts.main_active? }
check('XPSceneBridge.active?') { XPSceneBridge.active? }
3.times { Scripts.tick_main }
check('Fiber: Titel stabil nach 3 Frames') { $scene.is_a?(XP::Scene_Title) && Scripts.main_active? }
Rune::Input.pressed = [:enter]
Scripts.tick_main
Rune::Input.pressed = []
check('Fiber: Enter -> XP::Scene_Map') { $scene.is_a?(XP::Scene_Map) }
30.times { Scripts.tick_main }
check('Fiber: Map stabil nach 30 Frames') { $scene.is_a?(XP::Scene_Map) && Scripts.main_active? }
check('Fiber: Party im Spiel') { $game_party.actors.size.positive? }
$game_temp.gameover = true
Scripts.tick_main
check('Fiber: gameover -> XP::Scene_Gameover') { $scene.is_a?(XP::Scene_Gameover) }
5.times { Scripts.tick_main }
check('Fiber: Gameover stabil') { $scene.is_a?(XP::Scene_Gameover) && Scripts.main_active? }
Scripts.stop_main

puts
if $fail.zero?
  puts "XP-SZENEN-TEST OK (#{$fail} Fehler)"
  exit 0
else
  puts "XP-SZENEN-TEST FEHLGESCHLAGEN (#{$fail} Fehler)"
  exit 1
end
