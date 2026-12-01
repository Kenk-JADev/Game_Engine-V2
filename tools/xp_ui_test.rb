#encoding: utf-8
# ============================================================================
#  Kopfloser Test für B-XP: Die XP-Defaultscripts aus dem Script-Editor besitzen
#  die UI (Menü/Titel/Text), sobald der Main-Fiber sie treibt. Das eingebaute
#  Esc-Menü und die Engine-Szenen bleiben nur der Fallback ohne Main-Fiber.
#
#     ruby -I game/engine tools/xp_ui_test.rb
#  Exit-Code 0 = alles grün.
#
#  Der Test lädt die Game-Moduldefinitionen aus game/main.rb OHNE den Kaltstart
#  (Game.setup am Dateiende wird entfernt - der braucht die volle Engine-Welt).
#  So sind die echten Helfer (xp_ui_active?/xp_menu_scene?/menu_szene?) prüfbar,
#  ohne D3D/Fenster/Terrain. Die XP-Szenen werden als leichte Attrappen gesetzt.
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

# main.rb requiret diese Module nur "unless defined?" - hier vorab stubben,
# damit die Definitionen ohne die volle Engine laden.
%w[Sounds TempActions Shop NameInput ScreenFx ImageLoader Pictures Tilesets].each do |m|
  Object.const_set(m, Module.new) unless Object.const_defined?(m)
end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
require 'vec3'
require 'node'
require 'scene'
require 'pick'

# Game-Moduldefinitionen laden, ohne den Kaltstart auszuführen.
quelle = File.read(File.join(Rune::ROOT, 'game', 'main.rb'), encoding: 'utf-8')
quelle = quelle.sub(/^Sounds\.register_all.*$/, '# (Test: Sounds.register_all entfernt)')
quelle = quelle.rstrip
raise 'main.rb endet nicht mehr auf Game.setup - Test anpassen' unless quelle.end_with?('Game.setup')
quelle = quelle[0...-('Game.setup'.length)] + "# (Test: Game.setup entfernt)\n"
TOPLEVEL_BINDING.eval(quelle, 'game/main.rb', 1)

# ---- XP-Modus-Attrappen -----------------------------------------------------
module XPBoot
  @loaded = true
  def self.scenes_loaded? = @loaded
  def self.scenes_loaded=(v)
    @loaded = v
  end
end
module Scripts
  @active = true
  def self.main_active? = @active
  def self.main_active=(v)
    @active = v
  end
end
module XP
  class Scene_Map; end
  class Scene_Menu; end
  class Scene_Title; end
  class Scene_Item; end
end
class Scene_Selectable; end   # Engine-Basis (Attrappe für den Fallback-Pfad)

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

puts '== B-XP: XP-Defaultscripts besitzen die UI =='
check('xp_ui_active? wenn Szenen geladen + Main-Fiber aktiv') { Game.xp_ui_active? }
check('xp_ui_active? false ohne Main-Fiber') do
  Scripts.main_active = false
  r = Game.xp_ui_active?
  Scripts.main_active = true
  r == false
end
check('xp_ui_active? false ohne geladene Szenen') do
  XPBoot.scenes_loaded = false
  r = Game.xp_ui_active?
  XPBoot.scenes_loaded = true
  r == false
end
check('XP::Scene_Map ist KEINE UI-Szene (treibt die Karte)') do
  $scene = XP::Scene_Map.new
  Game.xp_menu_scene? == false && Game.menu_szene? == false
end
check('XP::Scene_Menu ist eine UI-Szene (Welt hält an)') do
  $scene = XP::Scene_Menu.new
  Game.xp_menu_scene? && Game.menu_szene?
end
check('XP::Scene_Title ist eine UI-Szene') do
  $scene = XP::Scene_Title.new
  Game.xp_menu_scene? && Game.menu_szene?
end
check('XP::Scene_Item ist eine UI-Szene') do
  $scene = XP::Scene_Item.new
  Game.xp_menu_scene? && Game.menu_szene?
end
check('Engine-Scene_Selectable bleibt Fallback (ohne Main-Fiber)') do
  Scripts.main_active = false
  $scene = Scene_Selectable.new
  r = Game.menu_szene?
  Scripts.main_active = true
  r == true
end
check('Ohne XP-Szenen: keine XP-UI (Fallback auf Engine)') do
  XPBoot.scenes_loaded = false
  $scene = XP::Scene_Menu.new
  r = Game.xp_menu_scene?
  XPBoot.scenes_loaded = true
  r == false
end
check('nil-$scene ist keine UI-Szene') do
  $scene = nil
  Game.xp_menu_scene? == false
end

puts '== B-XP: Esc-Menü-Deferral nur wenn XP::Scene_Map treibt =='
# Engine-Scene_Map (Attrappe): das eingebaute Esc-Menü bleibt der Fallback.
class Scene_Map; end
check('xp_map_scene? true wenn XP::Scene_Map die Karte treibt') do
  $scene = XP::Scene_Map.new
  Game.xp_map_scene? == true
end
check('xp_map_scene? false bei Engine-Scene_Map (Esc-Menü-Fallback bleibt)') do
  $scene = Scene_Map.new
  Game.xp_map_scene? == false
end
check('xp_map_scene? false ohne Main-Fiber (Fallback)') do
  Scripts.main_active = false
  $scene = XP::Scene_Map.new
  r = Game.xp_map_scene?
  Scripts.main_active = true
  r == false
end
check('XP::Scene_Menu unterdrückt das Esc-Menü nicht doppelt (UI-Szene)') do
  $scene = XP::Scene_Menu.new
  # Menü-Szene hält die Welt an; das eingebaute Menü wird nicht geöffnet.
  Game.menu_szene? && Game.xp_map_scene? == false
end

puts '== B-XP: Custom-Code (Entwickler-Overrides im Script-Editor) =='
# Entwickler dürfen XP-Szenen unterklassen oder überschreiben. Die Erkennung
# muss die Vererbungskette prüfen, nicht nur den exakten Klassennamen.
class MyMapScene < XP::Scene_Map; end
class MyMenuScene < XP::Scene_Menu; end
check('Entwickler-Unterklasse von XP::Scene_Map wird als Karte erkannt') do
  $scene = MyMapScene.new
  Game.xp_map_scene? && Game.xp_menu_scene? == false
end
check('Entwickler-Unterklasse von XP::Scene_Menu wird als UI-Szene erkannt') do
  $scene = MyMenuScene.new
  Game.xp_menu_scene? && Game.menu_szene? && Game.xp_map_scene? == false
end
check('Entwickler überschreibt XP::Scene_Menu (Reopen) — bleibt UI-Szene') do
  XP::Scene_Menu.class_eval { def custom_marker = true }
  $scene = XP::Scene_Menu.new
  $scene.custom_marker && Game.xp_menu_scene? && Game.menu_szene?
end
check('Eigene Nicht-XP-Szene fällt auf den Engine-Pfad zurück') do
  eigene = Class.new(Scene_Selectable).new
  $scene = eigene
  Game.xp_menu_scene? == false && Game.menu_szene? == true
end

puts($fail.zero? ? 'XP-UI-TEST OK (0 Fehler)' : "XP-UI-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
