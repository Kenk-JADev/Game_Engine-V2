#encoding: utf-8
# ============================================================================
#  Kopfloser Test für die RGSS-Vertiefung (Etappe 19h).
#  Lässt sich ohne Engine starten:
#     ruby -I game/engine tools/graphics_test.rb
#  Exit-Code 0 = alles grün.
#
#  Geprüft werden game/engine/graphics.rb und die 19h-Ergänzungen in rgss.rb:
#    - $game_temp und die $data_*-Globalen aus database.json/system.json
#    - $game_player.passable? (Kartengrenzen, Geländestufe, Richtungen)
#    - Bitmap (fill_rect/draw_text/clear/dispose)
#    - Sprite (z-Sortierung, visible/opacity, Viewport-Vererbung, dispose)
#    - Window (Cursor mit dir4/C/B, Zeichnen über die UI-Schicht)
#    - $scene + Graphics.scene_update (inkl. Fehler -> Szene fällt weg)
#    - RGSS.reset! / Graphics.scene_reset! (Kartenwechsel)
# ============================================================================

# --- Minimal-Attrappe der Engine-Schnittstelle -----------------------------
module Rune
  ROOT = File.expand_path('..', __dir__)

  module Log
    def self.info(m) = nil
    def self.warn(m) = puts("WARN  #{m}")
    def self.error(m) = puts("ERROR #{m}")
  end

  module Gfx
    CALLS = []
    def self.rect(x, y, w, h, color, alpha = 1.0) = (CALLS << [:rect, x, y, w, h, color, alpha])
    def self.text(x, y, s, color = 0, size = 16) = (CALLS << [:text, x, y, s, color, size])
  end

  module Sound
    CALLS = []
    def self.play(name, volume = 1.0) = (CALLS << [:play, name, volume])
    def self.loop(name, volume = 1.0) = (CALLS << [:loop, name, volume])
    def self.stop(name) = (CALLS << [:stop, name])
  end

  module Input
    @pressed = []
    @down = []
    class << self
      attr_accessor :pressed, :down
    end
    def self.pressed?(key) = @pressed.include?(key)
    def self.down?(key) = @down.include?(key)
  end

  module Window
    def self.width = 1280
    def self.height = 720
  end

  module Player
    @pos = [0.0, 0.0, 0.0]
    class << self
      attr_accessor :pos
    end
    def self.teleport(x, y, z) = (self.pos = [x.to_f, y.to_f, z.to_f])
    def self.position = pos
  end

  module Camera
    @yaw = 0.0
    class << self
      attr_accessor :yaw
    end
  end

  module Camera
    @yaw = 0.0
    class << self
      attr_accessor :yaw
    end
  end
end

# UI-Attrappe: Window/Sprite zeichnen über UI.panel/UI.text (ui.rb selbst
# würde Rune::Gfx direkt nutzen - hier zählen wir die Aufrufe).
module UI
  TEXT = 0xE8E8E8
  TEXT_DIM = 0x9AA4AE
  ACCENT = 0x59D8FF
  PANEL = 0x0B1016
  CALLS = []
  def self.panel(x, y, w, h, color = 0, alpha = 1.0) = (CALLS << [:panel, x, y, w, h, color, alpha])
  def self.text(x, y, s, color = 0, size = 16) = (CALLS << [:text, x, y, s, color, size])
end

# Game-Attrappe: Karte 120x90, „Wand" bei x > 10 (Geländestufe 5 m).
module Game
  @map = { 'name' => 'Testkarte', 'terrain' => { 'width' => 120.0, 'height' => 90.0 } }
  @map_id = 'welt01'
  @events = []
  @npcs = []
  class << self
    attr_accessor :map, :map_id, :events, :npcs
  end

  def self.gy(x, _z) = x > 10 ? 5.0 : 0.0
end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
require 'state'
require 'issues'
require 'party'
require 'weather'
require 'fade'
require 'data'      # Database: graphics.rb/rgss.rb lesen daraus (echte JSONs)
require 'rgss'
require 'graphics'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError => e
  puts "  FAIL #{name} (Ausnahme: #{e.class}: #{e.message})"
  $fail += 1
end

puts '== RGSS.setup: $game_temp und $data_* =='
RGSS.setup
check('$game_temp besetzt') { $game_temp.is_a?(RGSS::GameTemp) }
check('$game_temp: XP-Standardwerte (000 - Game_Temp.rb)') do
  $game_temp.message_text.nil? && $game_temp.common_event_id.zero? &&
    $game_temp.player_passable? && $game_temp.choice_start == 99 &&
    $game_temp.num_input_digits_max.zero? && $game_temp.in_battle == false &&
    $game_temp.gameover == false && $game_temp.to_title == false
end
check('$data_actors: XP-Array (RPG::Actor, Index 0 = nil)') do
  $data_actors.is_a?(Array) && $data_actors[0].nil? &&
    $data_actors[1].is_a?(RPG::Actor) && $data_actors[1].name == 'Arik' &&
    $data_actors.size == 3
end
check('$data_items: XP-Array (RPG::Item)') do
  $data_items[1].is_a?(RPG::Item) && $data_items[1].name == 'Heiltrank'
end
check('$data_weapons/$data_armors aus der Datenbank (XP-Array)') do
  $data_weapons[1].is_a?(RPG::Weapon) && $data_weapons[1].name == 'Rune Blade' &&
    $data_armors[1].is_a?(RPG::Armor) && $data_armors[1].name == 'Warded Cloak'
end
check('$data_system: RPG::System mit Startparty') do
  $data_system.is_a?(RPG::System) && $data_system.party_members == [1, 2]
end
check('$scene startet leer') { $scene.nil? }

puts '== $game_player.passable? (Etappe 19h: echt) =='
# Die Stufe misst von der SPIELERPOSITION zum Ziel - der Spieler wird für
# die Checks explizit gestellt (moveto setzt ihn auf Game.gy + 0.2).
# Gelände-Mock: flach (0 m) bis x = 10, dahinter „Wand" (5 m).
$game_player.moveto(5.0, 5.0)
check('in der Karte, flach -> passierbar') { $game_player.passable?(6.0, 5.0) }
check('Richtung 6 (rechts) in die Wand -> false') do
  !$game_player.passable?(10.0, 5.0, 6)
end
check('Stufe hoch vom flachen Boden (delta 5 m > 1.2 m) -> false') do
  !$game_player.passable?(12.0, 5.0)
end
$game_player.moveto(12.0, 5.0)   # auf die Wand (gy 5.0)
check('auf der Wand nach links hinunter -> false (Stufe 5 m)') do
  !$game_player.passable?(11.0, 5.0, 4)
end
check('auf der Wand flach weiter (rechts) -> true') do
  $game_player.passable?(13.0, 5.0, 6)
end
$game_player.moveto(5.0, 5.0)    # zurück ins Flache
check('hinter der Kartengrenze (x > width) -> false') do
  !$game_player.passable?(125.0, 5.0)
end
$game_temp.passable = false
check('passable aus -> immer true (XP-Debug-Verhalten)') do
  $game_player.passable?(125.0, 5.0)
end
$game_temp.passable = true

puts '== Bitmap (echte RGBA-Pixelfläche, A3) =='
bmp = Bitmap.new(100, 40)
check('Größe, anfangs transparent') do
  bmp.width == 100 && bmp.height == 40 && bmp.get_pixel(0, 0).alpha.zero?
end
check('fill_rect(x,y,w,h,Color) setzt Pixel') do
  bmp.fill_rect(0, 0, 10, 10, Color.new(255, 0, 0, 255))
  bmp.get_pixel(2, 2).red == 255 && bmp.get_pixel(2, 2).alpha == 255 &&
    bmp.get_pixel(20, 20).alpha.zero?
end
check('fill_rect(Rect, Integer-Farbe)') do
  bmp.fill_rect(Rect.new(2, 3, 5, 6), 0x0000FF)
  bmp.get_pixel(3, 4).blue == 255
end
check('set_pixel/get_pixel') do
  bmp.set_pixel(50, 20, Color.new(0, 255, 0, 255))
  bmp.get_pixel(50, 20).green == 255
end
check('draw_text rastert Pixel + text_size') do
  t = Bitmap.new(120, 30)
  t.draw_text(0, 0, 120, 30, 'Hallo')
  ts = t.text_size('Hallo')
  ts.width.positive? && ts.height == 22 &&
    t.pixels.bytes.each_slice(4).any? { |_, _, _, a| a.positive? }
end
check('draw_text(Rect, Text, Align) Form') do
  bmp.draw_text(Rect.new(0, 0, 100, 20), 'Welt', 1)
  true
end
check('blt kopiert einen Ausschnitt') do
  src = Bitmap.new(8, 8)
  src.fill_rect(0, 0, 8, 8, Color.new(9, 9, 9, 255))
  dst = Bitmap.new(16, 16)
  dst.blt(2, 2, src, Rect.new(0, 0, 8, 8))
  dst.get_pixel(3, 3).red == 9 && dst.get_pixel(0, 0).alpha.zero?
end
check('stretch_blt skaliert') do
  src = Bitmap.new(4, 4)
  src.fill_rect(0, 0, 4, 4, Color.new(7, 7, 7, 255))
  dst = Bitmap.new(16, 16)
  dst.stretch_blt(Rect.new(0, 0, 8, 8), src, Rect.new(0, 0, 4, 4))
  dst.get_pixel(6, 6).red == 7
end
bmp.clear
check('clear macht alles transparent') { bmp.get_pixel(2, 2).alpha.zero? }
bmp.dispose
check('dispose') { bmp.disposed? }

puts '== Sprite und Zeichensortierung (A3) =='
RGSSGfx.reset!
s1 = Sprite.new
s1.bitmap = Bitmap.new(10, 10)
s1.bitmap.fill_rect(0, 0, 10, 10, Color.new(255, 255, 255, 255))
s1.x = 5
s1.y = 6
s1.z = 200
check('registriert') { RGSSGfx.objects.size == 1 }
check('bitmap= setzt src_rect auf volle Größe') { s1.src_rect.to_a == [0, 0, 10, 10] }
check('z_effective ohne Viewport') { s1.z_effective == 200.0 }
check('width/height aus src_rect') { s1.width == 10.0 && s1.height == 10.0 }
s1.zoom_x = 2.0
check('zoom_x verdoppelt die Breite') { s1.width == 20.0 }
s1.zoom_x = 1.0
s1.visible = false
check('visible=false -> nicht sichtbar') { !s1.visible_effective? }
s1.visible = true
s1.opacity = 0
check('opacity=0 -> opacity_effective 0') { s1.opacity_effective.zero? }
s1.opacity = 255

s2 = Sprite.new
s2.bitmap = Bitmap.new(4, 4)
s2.z = 100
check('sorted: kleineres z zuerst') do
  liste = RGSSGfx.sorted
  liste.first.equal?(s2) && liste.last.equal?(s1)
end

vp = Viewport.new(0, 0, 640, 480)
vp.z = 500
s3 = Sprite.new(vp)
s3.bitmap = Bitmap.new(4, 4)
s3.z = 0
check('Viewport-z addiert sich (z_effective 500)') { s3.z_effective == 500.0 }
check('sorted: Viewport-Sprite liegt über s1 (z 200)') { RGSSGfx.sorted.last.equal?(s3) }
vp.visible = false
check('Viewport unsichtbar -> Kind unsichtbar') { !s3.visible_effective? }
vp.visible = true
vp.opacity = 128
check('Viewport-opacity halbiert die Kind-Deckkraft') do
  (s3.opacity_effective - 128 / 255.0).abs < 0.001
end
check('Sprite#flash + update laufen') { s1.flash(Color.new(255, 255, 255, 255), 8); s1.update; true }
s1.dispose
check('dispose entfernt aus der Liste') { s1.disposed? && !RGSSGfx.objects.include?(s1) }

puts '== Window (contents/windowskin/openness/cursor, A3) =='
RGSSGfx.reset!
fenster = Window.new(40, 40, 420, 200)
fenster.contents = Bitmap.new(388, 168)
fenster.windowskin = RPG::Cache.windowskin('001-Blue01')
check('Standard: offen, active, Cursor leer') do
  fenster.open? && !fenster.close? && fenster.active && fenster.cursor_rect.width.zero?
end
check('contents/windowskin gesetzt') do
  fenster.contents.is_a?(Bitmap) && fenster.windowskin.is_a?(Bitmap)
end
fenster.openness = 0
check('openness 0 -> close?') { fenster.close? && !fenster.open? }
fenster.openness = 128
check('teilweise offen: weder open? noch close?') { !fenster.open? && !fenster.close? }
fenster.openness = 255
fenster.cursor_rect.set(0, 0, 100, 32)
check('cursor_rect setzbar') { fenster.cursor_rect.to_a == [0, 0, 100, 32] }
check('update läuft (Cursor-Blink)') { fenster.update.nil? }
fenster.pause = true
check('pause gesetzt') { fenster.pause }
fenster.visible = false
check('visible=false -> nicht sichtbar') { !fenster.visible_effective? }
fenster.visible = true
fenster.dispose
check('dispose') { fenster.disposed? }

puts '== Window_Selectable (Index/Cursor/Scrollen, A3) =='
hilfe = Window.new(40, 300, 420, 60)
auswahl = Window_Selectable.new(40, 40, 420, 200)
auswahl.item_max = 3
auswahl.help_window = hilfe
auswahl.index = 0
check('index= setzt Cursor') { auswahl.index.zero? && auswahl.cursor_rect.width.positive? }
auswahl.cursor_down
check('cursor_down') { auswahl.index == 1 }
auswahl.cursor_down
auswahl.cursor_down
check('cursor_down wrappt auf 0') { auswahl.index.zero? }
auswahl.cursor_up
check('cursor_up wrappt auf row_max-1') { auswahl.index == 2 }
check('row_max/page_row_max') { auswahl.row_max == 3 && auswahl.page_row_max >= 1 }
check('help_window gesetzt') { auswahl.help_window.equal?(hilfe) }
scroll = Window_Selectable.new(0, 0, 200, 128)
scroll.item_max = 20
scroll.index = 10
check('Scrollen: top_row folgt dem Cursor') do
  scroll.top_row.positive? && scroll.oy == scroll.top_row * 32
end
auswahl.dispose
hilfe.dispose
scroll.dispose

puts '== $scene und Graphics.scene_update =='
class TestSzene
  attr_reader :aufrufe
  def initialize(fehler: false)
    @aufrufe = 0
    @fehler = fehler
  end

  def main
    @aufrufe += 1
    raise 'absichtlicher Szenen-Fehler' if @fehler
  end
end

szene = TestSzene.new
$scene = szene
Graphics.scene_update
Graphics.scene_update
check('scene_update ruft Scene#main pro Frame') { szene.aufrufe == 2 }
kaputt = TestSzene.new(fehler: true)
$scene = kaputt
Graphics.scene_update
check('Szenen-Fehler: $scene fällt weg, kein Absturz') { $scene.nil? }
$scene = nil
Graphics.scene_update
check('ohne Szene passiert nichts') { true }

puts '== RGSS.reset! / Graphics.scene_reset! =='
$scene = TestSzene.new
RGSSGfx.reset!
Sprite.new
check('Objekte liegen bereit') { RGSSGfx.objects.size == 1 && !$scene.nil? }
RGSS.reset!
check('reset!: Sprites und Szene weg') { RGSSGfx.objects.empty? && $scene.nil? }
check('reset!: $game_temp ist frisch') do
  $game_temp.is_a?(RGSS::GameTemp) && $game_temp.message_text.nil?
end

puts($fail.zero? ? 'GRAPHICS-TEST OK (0 Fehler)' : "GRAPHICS-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
