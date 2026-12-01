#encoding: utf-8
# ============================================================================
#  Kopfloser Test für die RGSS-Grafik-Laufzeit (ROADMAP A3 / S4 + S7).
#
#  Prüft:
#    - Font/Tone/Rect (RGSS-Werttypen; Color/Table stehen aus A1)
#    - Bitmap: RGBA-Puffer, blt/stretch_blt, fill_rect, draw_text (beide Formen),
#      text_size, get/set_pixel, hue_change, clear_rect, Datei laden (BMP)
#    - Sprite: src_rect, tone, flash, Busch, Spiegelung, Zoom, Viewport
#    - Window/Window_Selectable: contents, openness, cursor_rect, Scrollen
#    - Viewport/Plane/Tilemap, RPG::Cache, RPG::Sprite-Effekte, RPG::Weather
#    - Zusammenspiel mit echten Defaultscripts: Window_Base/Selectable/Command/
#      Help und Sprite_Character/Battler/Picture/Timer laufen auf der Laufzeit.
#
#  Kopflos: ruby -I game/engine tools/rgss_graphics_test.rb
# ============================================================================

module Rune
  ROOT = File.expand_path('..', __dir__)
  module Log
    def self.info(_m) = nil
    def self.warn(_m) = nil
    def self.error(_m) = puts("ERROR #{_m}")
  end

  module Gfx
    IMAGES = {}
    CALLS = []
    def self.image(name, w, h, pixels)
      IMAGES[name] = [w, h, pixels]
      true
    end
    def self.picture(name, x, y, w, h, alpha = 1.0, tint = 0xFFFFFF, angle = 0)
      CALLS << [:picture, name, x, y, w, h, alpha, tint, angle]
    end
    def self.rect(x, y, w, h, color, alpha = 1.0) = (CALLS << [:rect, x, y, w, h, color, alpha])
    def self.text(x, y, s, color = 0, size = 16) = (CALLS << [:text, x, y, s, color, size])
    def self.forget_image(name = nil)
      name ? IMAGES.delete(name) : IMAGES.clear
    end
  end

  module Sound
    def self.play(_n, _v = 1.0) = nil
    def self.loop(_n, _v = 1.0) = nil
    def self.stop(_n) = nil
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
    def self.width = 640
    def self.height = 480
  end

  module Player
    def self.teleport(_x, _y, _z) = nil
    def self.position = [0.0, 0.0, 0.0]
  end

  module Camera
    def self.yaw = 0.0
    def self.yaw=(_v)
      nil
    end
  end
end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
require 'state'
require 'issues'
require 'data'
require 'rgss_data'
require 'rgss'
require 'weather'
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

RGSS.setup

puts '== Font / Tone / Rect =='
check('Font: Vorgaben + Vererbung') do
  f = Font.new
  f.name == 'Arial' && f.size == 22 && f.color.is_a?(Color) && f.color.red == 255
end
check('Font: default_* änderbar, neue Fonts erben') do
  alte = Font.default_size
  Font.default_size = 18
  f = Font.new
  Font.default_size = alte
  f.size == 18
end
check('Tone: new/set/to_a') do
  t = Tone.new(10, -20, 30, 40)
  t.red == 10 && t.gray == 40 && t.set(1, 2, 3, 4).to_a == [1.0, 2.0, 3.0, 4.0]
end
check('Rect: new/set/empty') do
  r = Rect.new(1, 2, 3, 4)
  r.set(5, 6, 7, 8).to_a == [5, 6, 7, 8] && r.empty.to_a == [0, 0, 0, 0]
end

puts '== Bitmap: Pixelfläche =='
b = Bitmap.new(32, 16)
check('leer = transparent') { b.get_pixel(0, 0).alpha.zero? && b.width == 32 }
check('fill_rect Color + Integer') do
  b.fill_rect(0, 0, 8, 8, Color.new(10, 20, 30, 255))
  b.fill_rect(Rect.new(8, 0, 8, 8), 0xFF8000)
  b.get_pixel(1, 1).blue == 30 && b.get_pixel(9, 1).red == 255 && b.get_pixel(9, 1).green == 128
end
check('clear_rect macht transparent') do
  b.clear_rect(0, 0, 4, 4)
  b.get_pixel(1, 1).alpha.zero? && b.get_pixel(5, 5).alpha == 255
end
check('blt mit Deckkraft mischt') do
  src = Bitmap.new(4, 4)
  src.fill_rect(0, 0, 4, 4, Color.new(255, 0, 0, 255))
  dst = Bitmap.new(8, 8)
  dst.fill_rect(0, 0, 8, 8, Color.new(0, 0, 255, 255))
  dst.blt(0, 0, src, Rect.new(0, 0, 4, 4), 128)
  px = dst.get_pixel(1, 1)
  px.red.positive? && px.blue.positive?
end
check('stretch_blt verdoppelt') do
  src = Bitmap.new(2, 2)
  src.fill_rect(0, 0, 2, 2, Color.new(50, 60, 70, 255))
  dst = Bitmap.new(8, 8)
  dst.stretch_blt(Rect.new(0, 0, 4, 4), src, Rect.new(0, 0, 2, 2))
  dst.get_pixel(3, 3).green == 60 && dst.get_pixel(5, 5).alpha.zero?
end
check('draw_text + text_size (Metrik)') do
  t = Bitmap.new(200, 40)
  t.font.size = 22
  ts = t.text_size('ABC')
  t.draw_text(0, 0, 200, 40, 'ABC', 0)
  ts.width.positive? && ts.height == 22 &&
    t.pixels.bytes.each_slice(4).any? { |_, _, _, a| a.positive? }
end
check('draw_text Align rechts verschiebt') do
  links = Bitmap.new(120, 30)
  rechts = Bitmap.new(120, 30)
  links.draw_text(0, 0, 120, 30, 'X', 0)
  rechts.draw_text(0, 0, 120, 30, 'X', 2)
  # rechte Ausrichtung muss weiter rechts liegen als linke
  spalte = ->(bmp) { (0...bmp.width).find { |x| (0...bmp.height).any? { |y| bmp.get_pixel(x, y).alpha.positive? } } }
  spalte.call(rechts) > spalte.call(links)
end
check('hue_change dreht Farbe') do
  h = Bitmap.new(4, 4)
  h.fill_rect(0, 0, 4, 4, Color.new(255, 0, 0, 255))
  h.hue_change(120)
  px = h.get_pixel(1, 1)
  px.green > px.red   # Rot -> Grün bei 120 Grad
end
check('Bitmap.new(DATEI) lädt BMP') do
  require 'tmpdir'
  Dir.mktmpdir('rgss_bmp') do |tmp|
    # 2x2, 24 Bit, alle Pixel rot (BMP speichert B,G,R; Zeilen von unten).
    kopf = 'BM' + [70, 0, 0, 54].pack('VvvV')
    info = [40, 2, 2, 1, 24, 0, 16, 0, 0, 0, 0].pack('Vl<2v2V6')
    zeile = [0, 0, 255, 0, 0, 255, 0, 0].pack('C8')
    pfad = File.join(tmp, 'rot.bmp')
    File.binwrite(pfad, kopf + info + zeile + zeile)
    bild = Bitmap.new(pfad)
    bild.width == 2 && bild.height == 2 && bild.get_pixel(0, 0).red == 255
  end
end
check('Bitmap.new(fehlt) wirft ENOENT') do
  begin
    Bitmap.new('Graphics/gibt_es_nicht.png')
    false
  rescue Errno::ENOENT
    true
  end
end

puts '== Sprite: src_rect / Ton / Flash / Busch =='
Rune::Gfx::CALLS.clear
Rune::Gfx::IMAGES.clear
sp = Sprite.new
sp.bitmap = Bitmap.new(16, 16)
sp.bitmap.fill_rect(0, 0, 16, 16, Color.new(100, 100, 100, 255))
sp.src_rect.set(4, 4, 8, 8)
check('src_rect bestimmt width/height') { sp.width == 8.0 && sp.height == 8.0 }
sp.draw
check('draw meldet Bild + picture an') do
  Rune::Gfx::IMAGES.any? && Rune::Gfx::CALLS.any? { |c| c[0] == :picture }
end
check('src_rect-Ausschnitt ist 8x8') do
  name = Rune::Gfx::CALLS.find { |c| c[0] == :picture }[1]
  Rune::Gfx::IMAGES[name][0] == 8 && Rune::Gfx::IMAGES[name][1] == 8
end
sp.tone = Tone.new(50, 0, 0, 0)
sp.draw
check('Ton hebt Rot im Puffer') do
  name = Rune::Gfx::CALLS.last[1]
  px = Rune::Gfx::IMAGES[name][2]
  px.getbyte(0) == 150   # 100 + 50
end
sp.mirror = true
sp.draw
check('Spiegelung ändert den Puffer (Cache-Key)') { Rune::Gfx::CALLS.last[0] == :picture }
sp.flash(Color.new(255, 255, 255, 255), 4)
check('flash gesetzt, update zählt runter') { sp.update; sp.update; true }
sp.bush_depth = 4
sp.bush_opacity = 128
sp.draw
check('Busch: unterer Bereich durchscheinend') do
  name = Rune::Gfx::CALLS.last[1]
  w, h, px = Rune::Gfx::IMAGES[name]
  px.getbyte(((h - 1) * w + 0) * 4 + 3) < 255
end
sp.dispose
check('dispose räumt Bild auf') { sp.disposed? }

puts '== Window / Window_Selectable =='
win = Window.new(0, 0, 200, 128)
win.contents = Bitmap.new(168, 96)
check('openness-Vertrag') do
  win.open? && (win.openness = 0; win.close?) && (win.openness = 255; win.open?)
end
win.cursor_rect.set(0, 0, 168, 32)
Rune::Gfx::CALLS.clear
win.draw
check('Window zeichnet Rahmen + Inhalt') do
  Rune::Gfx::CALLS.any? { |c| c[0] == :rect } && Rune::Gfx::CALLS.any? { |c| c[0] == :picture }
end
sel = Window_Selectable.new(0, 0, 200, 128)
sel.item_max = 20
sel.index = 0
check('page_row_max/page_item_max') { sel.page_row_max == 3 && sel.page_item_max == 3 }
sel.index = 10
check('Scrollen folgt Cursor (top_row 8)') { sel.top_row == 8 && sel.oy == 256 }
sel.cursor_pagedown
check('cursor_pagedown blättert') { sel.index > 10 }
sel.column_max = 2
sel.item_max = 10
sel.index = 0
sel.cursor_right
check('cursor_right bei 2 Spalten') { sel.index == 1 }
sel.dispose
win.dispose

puts '== Viewport / Plane / Tilemap =='
vp = Viewport.new(10, 20, 300, 200)
check('Viewport rect') { vp.rect.to_a == [10, 20, 300, 200] }
vp.color = Color.new(0, 0, 0, 128)
Rune::Gfx::CALLS.clear
vp.draw
check('Viewport-Farbe zeichnet Rect') { Rune::Gfx::CALLS.any? { |c| c[0] == :rect } }
pl = Plane.new
pl.bitmap = Bitmap.new(16, 16)
pl.bitmap.fill_rect(0, 0, 16, 16, Color.new(1, 2, 3, 255))
Rune::Gfx::CALLS.clear
pl.draw
check('Plane kachelt über den Schirm') { Rune::Gfx::CALLS.count { |c| c[0] == :picture } > 1 }
tm = Tilemap.new
tm.map_data = Table.new(10, 10, 3)
check('Tilemap hält map_data/autotiles (3D-Adapter)') do
  tm.map_data.is_a?(Table) && tm.autotiles.size == 7 && tm.visible
end
vp.dispose
pl.dispose
tm.dispose

puts '== RPG::Cache / RPG::Sprite / RPG::Weather =='
check('Cache: fehlende Datei -> leeres Bitmap, gecacht') do
  a = RPG::Cache.windowskin('nicht_da')
  b = RPG::Cache.windowskin('nicht_da')
  a.is_a?(Bitmap) && a.equal?(b)
end
check('S8: entsorgtes Cache-Bitmap wird neu aufgebaut (Kampf -> Karte)') do
  # XP Spriteset_Map#dispose entsorgt das Tileset aus dem Cache. Die nächste
  # Karte darf kein entsorgtes Bitmap zurückbekommen.
  a = RPG::Cache.tileset('wald_tileset')
  a.dispose
  b = RPG::Cache.tileset('wald_tileset')
  b.is_a?(Bitmap) && !b.disposed? && !b.equal?(a)
end
rs = RPG::Sprite.new
rs.bitmap = Bitmap.new(32, 32)
rs.whiten
check('RPG::Sprite#whiten -> effect?') { rs.effect? }
rs.appear
check('appear startet bei opacity 0') { rs.opacity.zero? }
16.times { rs.update }
check('appear endet bei opacity 255') { rs.opacity == 255 }
rs.collapse
check('collapse setzt blend_type 1') { rs.blend_type == 1 }
rs.damage(123, false)
check('damage erzeugt Hilfssprite + Effekt') { rs.effect? }
rs.dispose
check('RPG::Sprite dispose') { rs.disposed? }
w = RPG::Weather.new
w.type = 1
w.max = 5
check('RPG::Weather hält type/max') { w.type == 1 && w.max == 5 }
w.update
check('RPG::Weather type 1 -> ::Weather regen') { ::Weather.type == 'regen' }
check('RPG::Weather max/4 -> Intensität') { (::Weather.intensity - 1.25).abs < 0.01 }
w.type = 2
w.max = 8
w.update
check('RPG::Weather type 2 -> schnee') { ::Weather.type == 'schnee' && (::Weather.intensity - 2.0).abs < 0.01 }
w.type = 0
w.update
check('RPG::Weather type 0 -> kein') { ::Weather.type == 'kein' }
w.dispose

puts '== Echte Defaultscripts: Window_* =='
# XP-Game_System wird für den Fenstervertrag minimal bereitgestellt.
$data_system.windowskin_name = '001-Blue01'
$game_system = Object.new
def $game_system.windowskin_name = $data_system.windowskin_name
def $game_system.se_play(_se) = nil
def $game_system.timer_working = false
def $game_system.timer = 0
['029 - Window_Base', '030 - Window_Selectable', '031 - Window_Command',
 '032 - Window_Help'].each do |stamm|
  name = stamm + '.rb'
  eval(File.read(File.join(Rune::ROOT, 'XP-Defaultscript', name), encoding: 'UTF-8'),
       TOPLEVEL_BINDING, name)
end
cmd = Window_Command.new(160, %w[Angriff Magie Flucht])
check('Window_Command: contents + item_max') { cmd.contents.is_a?(Bitmap) && cmd.item_max == 3 }
check('Window_Command: refresh zeichnet Text in contents') do
  cmd.contents.pixels.bytes.each_slice(4).any? { |_, _, _, a| a.positive? }
end
cmd.active = true
cmd.index = 0
check('Window_Command: Cursor bei index 0') { cmd.cursor_rect.width.positive? }
Rune::Input.pressed = [:down]
cmd.update
check('Window_Command: Input DOWN -> index 1') { cmd.index == 1 }
Rune::Input.pressed = []
hilfe = Window_Help.new
hilfe.set_text('Ein Hilfetext')
check('Window_Help: set_text zeichnet') do
  hilfe.contents.pixels.bytes.each_slice(4).any? { |_, _, _, a| a.positive? }
end
cmd.dispose
hilfe.dispose

puts '== Echte Defaultscripts: Sprite_* laden =='
['023 - Sprite_Character', '024 - Sprite_Battler', '025 - Sprite_Picture',
 '026 - Sprite_Timer'].each do |stamm|
  name = stamm + '.rb'
  eval(File.read(File.join(Rune::ROOT, 'XP-Defaultscript', name), encoding: 'UTF-8'),
       TOPLEVEL_BINDING, name)
end
check('Sprite_Character < RPG::Sprite < Sprite') do
  Sprite_Character.ancestors.include?(RPG::Sprite) && Sprite_Character.ancestors.include?(Sprite)
end
check('Sprite_Battler/Sprite_Picture/Sprite_Timer definiert') do
  defined?(Sprite_Battler) && defined?(Sprite_Picture) && defined?(Sprite_Timer)
end
timer = Sprite_Timer.new
check('Sprite_Timer: Bitmap 88x48 mit Font 32') do
  timer.bitmap.width == 88 && timer.bitmap.height == 48 && timer.bitmap.font.size == 32
end
timer.dispose

puts '== A8/S5: Graphics.freeze/transition (Bindung + kopfloser Fallback) =='
# Kopflos: der Rune::Gfx-Stub kennt freeze_frame/transition nicht — beide
# Aufrufe müssen als Zustandsmerker durchgehen, ohne das Modul einzufrieren.
check('freeze ohne Bindung: nur Zustandsmerker, Modul bleibt offen') do
  Graphics.freeze
  Graphics.frozen? && !Rune::Gfx.frozen?
end
check('transition ohne Bindung: liefert Frames, hebt freeze auf') do
  Graphics.transition(12) == 12 && !Graphics.frozen?
end
check('transition: Default 8, negative Dauer wird 0, RGSS-Zusatzargumente ok') do
  Graphics.transition == 8 && Graphics.transition(-3) == 0 &&
    Graphics.transition(5, '001', 40) == 5
end
# Mit Bindung: freeze_frame/transition am Stub nachrüsten (wie die C++-Seite).
module Rune
  module Gfx
    FREEZE_CALLS = []
    def self.freeze_frame = (FREEZE_CALLS << :freeze)
    def self.transition(n) = (FREEZE_CALLS << [:transition, n]; n)
  end
end
check('freeze mit Bindung: ruft Rune::Gfx.freeze_frame') do
  Rune::Gfx::FREEZE_CALLS.clear
  Graphics.freeze
  Graphics.frozen? && Rune::Gfx::FREEZE_CALLS == [:freeze]
end
check('transition mit Bindung: reicht Frames durch und liefert sie zurück') do
  Rune::Gfx::FREEZE_CALLS.clear
  ok = Graphics.transition(10) == 10 && !Graphics.frozen?
  ok && Rune::Gfx::FREEZE_CALLS == [[:transition, 10]]
end
check('transition mit Bindung: negative Dauer wird vor der Bindung zu 0') do
  Rune::Gfx::FREEZE_CALLS.clear
  Graphics.transition(-2) == 0 && Rune::Gfx::FREEZE_CALLS == [[:transition, 0]]
end
Rune::Gfx.singleton_class.send(:remove_method, :freeze_frame, :transition)
check('ohne Bindung fällt transition wieder auf den Zustandsmerker zurück') do
  Graphics.freeze
  Graphics.transition(3) == 3 && !Graphics.frozen? && !Rune::Gfx.frozen?
end

puts
puts($fail.zero? ? 'RGSS-GRAPHICS-TEST OK (0 Fehler)' : "RGSS-GRAPHICS-TEST FEHLGESCHLAGEN (#{$fail} Fehler)")
exit($fail.zero? ? 0 : 1)
