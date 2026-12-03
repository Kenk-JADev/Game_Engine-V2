#encoding: utf-8
# ============================================================================
#  RGSS-Grafik-Laufzeit (ROADMAP A3 / Stufen S4 + S7).
#
#  Zielarchitektur A0: Die Spiellogik kommt aus den RGSS-Defaultscripts. Diese
#  Skripte (Window_*, Sprite_*, Spriteset_*) erwarten die echte RGSS1-Grafik:
#  Bitmap mit Pixelfläche und blt/draw_text, Sprite mit src_rect/tone/flash,
#  Window mit contents/windowskin/openness/cursor_rect, Viewport als Scher-
#  Region, dazu Font/Tone/Rect und RPG::Cache/RPG::Sprite/RPG::Weather.
#
#  Schichtung: Die Pixelfläche und ihre Operationen (blt, fill_rect, draw_text,
#  get/set_pixel) liegen als CPU-Referenz in Ruby und sind kopflos prüfbar. Das
#  Zeichnen läuft über die C++-Bindung Rune::Gfx (image/picture/rect/text aus
#  src/ruby/vm.cpp): Bitmap-Pixel werden als RGBA angemeldet und als Bild
#  gezeichnet. Ohne Renderer (kopflos) sind die Zeichenaufrufe stille No-Ops.
#
#  Color/Table stehen bereits aus A1 (rgss_data.rb). Font/Tone/Rect kommen hier
#  dazu. Die eingebaute Pixelschrift (rgss_font.rb) rastert draw_text kopflos;
#  echte Schrift-Rasterung über C++/GDI ist eine spätere Verfeinerung.
#
#  Kopflos testbar: ruby -I game/engine tools/rgss_graphics_test.rb
# ============================================================================

require 'rgss_data'   # A1: Color/Table (Font.default_color braucht Color)
require 'image_loader'
require 'rgss_font'

# ----------------------------------------------------------------------------
#  RGSSGfx - Register aller lebenden Zeichen-Objekte (Sprites/Fenster/Viewports/
#  Planes/Tilemaps). Graphics.draw zeichnet sie nach z sortiert.
# ----------------------------------------------------------------------------
module RGSSGfx
  @objects = []

  class << self
    attr_reader :objects
  end

  def self.register(objekt)
    @objects << objekt
    objekt
  end

  def self.unregister(objekt)
    @objects.delete(objekt)
    nil
  end

  def self.reset!
    @objects = []
    nil
  end

  def self.sorted
    @objects.each_with_index.reject { |o, _| o.disposed? || !o.visible_effective? }
            .sort_by { |o, i| [o.z_effective, i] }
            .map(&:first)
  end
end

# ----------------------------------------------------------------------------
#  Font - RGSS-Schriftvertrag. Font.default_* sind die globalen Vorgaben, neue
#  Bitmaps erben sie. XP nutzt name/size/bold/italic/color.
# ----------------------------------------------------------------------------
class Font
  @default_name = 'Arial'
  @default_size = 22
  @default_bold = false
  @default_italic = false
  @default_color = Color.new(255, 255, 255, 255)
  @default_out_color = Color.new(0, 0, 0, 128)
  @default_shadow = false

  class << self
    attr_accessor :default_name, :default_size, :default_bold, :default_italic,
                  :default_color, :default_out_color, :default_shadow
  end

  attr_accessor :name, :size, :bold, :italic, :color, :out_color, :shadow

  def initialize(name = Font.default_name, size = Font.default_size)
    @name = name
    @size = size
    @bold = Font.default_bold
    @italic = Font.default_italic
    @color = Font.default_color.dup
    @out_color = Font.default_out_color.dup
    @shadow = Font.default_shadow
  end

  def initialize_copy(other)
    @color = other.color.dup
    @out_color = other.out_color.dup
  end

  def self.exist?(name)
    true   # Systemschriften gelten als vorhanden (Projekt-Fonts/ folgt)
  end
end

# ----------------------------------------------------------------------------
#  Tone - RGSS-Farbton (additiv r/g/b -255..255, Graustufe 0..255).
# ----------------------------------------------------------------------------
class Tone
  attr_accessor :red, :green, :blue, :gray

  def initialize(red = 0, green = 0, blue = 0, gray = 0)
    @red = red.to_f
    @green = green.to_f
    @blue = blue.to_f
    @gray = gray.to_f
  end

  def set(red, green = 0, blue = 0, gray = 0)
    @red = red.to_f
    @green = green.to_f
    @blue = blue.to_f
    @gray = gray.to_f
    self
  end

  def initialize_copy(other)
    @red = other.red
    @green = other.green
    @blue = other.blue
    @gray = other.gray
  end

  def to_a
    [@red, @green, @blue, @gray]
  end

  def ==(other)
    other.is_a?(Tone) && other.to_a == to_a
  end
end

# ----------------------------------------------------------------------------
#  Rect - RGSS-Rechteck (x/y/width/height). text_size liefert ein Rect.
# ----------------------------------------------------------------------------
class Rect
  attr_accessor :x, :y, :width, :height

  def initialize(x = 0, y = 0, width = 0, height = 0)
    @x = x.to_i
    @y = y.to_i
    @width = width.to_i
    @height = height.to_i
  end

  def set(x, y, width, height)
    @x = x.to_i
    @y = y.to_i
    @width = width.to_i
    @height = height.to_i
    self
  end

  def empty
    @x = @y = @width = @height = 0
    self
  end

  def initialize_copy(other)
    @x = other.x
    @y = other.y
    @width = other.width
    @height = other.height
  end

  def to_a
    [@x, @y, @width, @height]
  end

  def ==(other)
    other.is_a?(Rect) && other.to_a == to_a
  end
end

# ----------------------------------------------------------------------------
#  Bitmap - echte RGBA-Pixelfläche. new(w,h) leer (transparent), new(datei) lädt
#  PNG/BMP über ImageLoader. Operationen arbeiten auf dem CPU-Puffer; das
#  Zeichnen meldet die Pixel über Rune::Gfx.image an.
# ----------------------------------------------------------------------------
class Bitmap
  attr_reader :width, :height, :revision
  attr_accessor :font

  def initialize(*args)
    @disposed = false
    @font = Font.new
    @revision = 0
    if args.size == 1 && args[0].is_a?(String)
      lade_datei(args[0])
    else
      @width = args[0].to_i
      @height = (args[1] || args[0]).to_i
      @width = 1 if @width < 1
      @height = 1 if @height < 1
      @pixels = "\x00".b * (@width * @height * 4)
    end
  end

  def disposed? = @disposed

  def dispose
    @disposed = true
    @pixels = nil
  end

  # RGBA-Puffer (binär). Nur lesend herausgeben; Mutationen über die Methoden.
  def pixels
    @pixels
  end

  def blt(x, y, src, src_rect, opacity = 255)
    return if @disposed || src.nil? || src.disposed?

    sx = src_rect.x
    sy = src_rect.y
    sw = src_rect.width
    sh = src_rect.height
    alpha = opacity.to_i.clamp(0, 255)
    sh.times do |dy|
      ty = y + dy
      next if ty < 0 || ty >= @height

      sw.times do |dx|
        tx = x + dx
        next if tx < 0 || tx >= @width

        s_off = ((sy + dy) * src.width + (sx + dx)) * 4
        next if s_off < 0 || s_off + 3 >= src.pixels.bytesize

        sa = src.pixels.getbyte(s_off + 3) * alpha / 255
        next if sa.zero?

        t_off = (ty * @width + tx) * 4
        mische_pixel(t_off, src.pixels.getbyte(s_off), src.pixels.getbyte(s_off + 1),
                     src.pixels.getbyte(s_off + 2), sa)
      end
    end
    @revision += 1
    self
  end

  def stretch_blt(dest_rect, src, src_rect, opacity = 255)
    return if @disposed || src.nil? || src.disposed?

    dw = dest_rect.width
    dh = dest_rect.height
    sw = src_rect.width
    sh = src_rect.height
    return if dw.zero? || dh.zero? || sw.zero? || sh.zero?

    alpha = opacity.to_i.clamp(0, 255)
    dh.times do |dy|
      ty = dest_rect.y + dy
      next if ty < 0 || ty >= @height

      sy = src_rect.y + dy * sh / dh
      dw.times do |dx|
        tx = dest_rect.x + dx
        next if tx < 0 || tx >= @width

        sx = src_rect.x + dx * sw / dw
        s_off = (sy * src.width + sx) * 4
        next if s_off < 0 || s_off + 3 >= src.pixels.bytesize

        sa = src.pixels.getbyte(s_off + 3) * alpha / 255
        next if sa.zero?

        t_off = (ty * @width + tx) * 4
        mische_pixel(t_off, src.pixels.getbyte(s_off), src.pixels.getbyte(s_off + 1),
                     src.pixels.getbyte(s_off + 2), sa)
      end
    end
    @revision += 1
    self
  end

  def fill_rect(*args)
    x, y, w, h, color = rechteck_argumente(args)
    r, g, b, a = farbe_zu_rgba(color)
    h.times do |dy|
      ty = y + dy
      next if ty < 0 || ty >= @height

      w.times do |dx|
        tx = x + dx
        next if tx < 0 || tx >= @width

        off = (ty * @width + tx) * 4
        @pixels.setbyte(off, r)
        @pixels.setbyte(off + 1, g)
        @pixels.setbyte(off + 2, b)
        @pixels.setbyte(off + 3, a)
      end
    end
    @revision += 1
    self
  end

  def clear
    @pixels = "\x00".b * (@width * @height * 4)
    @revision += 1
    self
  end

  def clear_rect(*args)
    x, y, w, h, = rechteck_argumente(args)
    h.times do |dy|
      ty = y + dy
      next if ty < 0 || ty >= @height

      w.times do |dx|
        tx = x + dx
        next if tx < 0 || tx >= @width

        off = (ty * @width + tx) * 4
        @pixels.setbyte(off, 0)
        @pixels.setbyte(off + 1, 0)
        @pixels.setbyte(off + 2, 0)
        @pixels.setbyte(off + 3, 0)
      end
    end
    @revision += 1
    self
  end

  # draw_text(x, y, w, h, text, align=0) oder draw_text(rect, text, align=0).
  def draw_text(*args)
    if args[0].is_a?(Rect)
      rect = args[0]
      text = args[1].to_s
      align = args[2] || 0
      x = rect.x
      y = rect.y
      w = rect.width
      h = rect.height
    else
      x, y, w, h = args[0].to_i, args[1].to_i, args[2].to_i, args[3].to_i
      text = args[4].to_s
      align = args[5] || 0
    end
    return self if text.empty? || w <= 0 || h <= 0

    tw, th = RGSSFont.text_size(text, @font.size)
    tx = case align
         when 1 then x + (w - tw) / 2
         when 2 then x + w - tw
         else x
         end
    ty = y + (h - th) / 2
    farbe = farbe_zu_rgba(@font.color)
    gw, gh, glyph = RGSSFont.rasterize(text, @font.size, farbe)
    gh.times do |dy|
      py = ty + dy
      next if py < 0 || py >= @height || py < y || py >= y + h

      gw.times do |dx|
        px = tx + dx
        next if px < 0 || px >= @width || px < x || px >= x + w

        g_off = (dy * gw + dx) * 4
        a = glyph.getbyte(g_off + 3)
        next if a.zero?

        t_off = (py * @width + px) * 4
        mische_pixel(t_off, glyph.getbyte(g_off), glyph.getbyte(g_off + 1),
                     glyph.getbyte(g_off + 2), a)
      end
    end
    @revision += 1
    self
  end

  def text_size(text)
    w, h = RGSSFont.text_size(text.to_s, @font.size)
    Rect.new(0, 0, w, h)
  end

  # RGSS: Bitmap#rect ist das volle Bitmap-Rechteck (z. B. für fill_rect/draw_text).
  def rect
    Rect.new(0, 0, @width, @height)
  end

  def get_pixel(x, y)
    return Color.new(0, 0, 0, 0) if x < 0 || y < 0 || x >= @width || y >= @height

    off = (y * @width + x) * 4
    Color.new(@pixels.getbyte(off), @pixels.getbyte(off + 1),
              @pixels.getbyte(off + 2), @pixels.getbyte(off + 3))
  end

  def set_pixel(x, y, color)
    return if x < 0 || y < 0 || x >= @width || y >= @height

    r, g, b, a = farbe_zu_rgba(color)
    off = (y * @width + x) * 4
    @pixels.setbyte(off, r)
    @pixels.setbyte(off + 1, g)
    @pixels.setbyte(off + 2, b)
    @pixels.setbyte(off + 3, a)
    @revision += 1
    self
  end

  # Farbton drehen (XP hue_change, Grad 0..360).
  def hue_change(hue)
    winkel = hue.to_f % 360
    return self if winkel.zero?

    (@width * @height).times do |i|
      off = i * 4
      r = @pixels.getbyte(off)
      g = @pixels.getbyte(off + 1)
      b = @pixels.getbyte(off + 2)
      h, s, v = rgb_zu_hsv(r, g, b)
      h = (h + winkel) % 360
      r2, g2, b2 = hsv_zu_rgb(h, s, v)
      @pixels.setbyte(off, r2)
      @pixels.setbyte(off + 1, g2)
      @pixels.setbyte(off + 2, b2)
    end
    @revision += 1
    self
  end

  private

  def lade_datei(pfad)
    bild = ImageLoader.load(pfad)
    raise Errno::ENOENT, pfad if bild.nil?

    @width = bild[0]
    @height = bild[1]
    @pixels = bild[2].dup
  end

  # Color-Objekt oder Integer 0xRRGGBB -> [r, g, b, a].
  def farbe_zu_rgba(color)
    if color.is_a?(Color)
      [color.red.to_i.clamp(0, 255), color.green.to_i.clamp(0, 255),
       color.blue.to_i.clamp(0, 255), color.alpha.to_i.clamp(0, 255)]
    elsif color.is_a?(Integer)
      [(color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF, 255]
    else
      [255, 255, 255, 255]
    end
  end

  # fill_rect/clear_rect: (x,y,w,h[,color]) oder (Rect[,color]).
  def rechteck_argumente(args)
    if args[0].is_a?(Rect)
      r = args[0]
      [r.x, r.y, r.width, r.height, args[1]]
    elsif args[0].is_a?(Hash)
      h = args[0]
      [h['x'] || 0, h['y'] || 0, h['w'] || h['width'] || @width,
       h['h'] || h['height'] || @height, args[1]]
    else
      [args[0].to_i, args[1].to_i, args[2].to_i, args[3].to_i, args[4]]
    end
  end

  # Quelle mit Deckkraft sa über das Ziel mischen (Source-Over).
  def mische_pixel(off, r, g, b, sa)
    da = @pixels.getbyte(off + 3)
    return if sa.zero?

    if sa >= 255 || da.zero?
      @pixels.setbyte(off, r)
      @pixels.setbyte(off + 1, g)
      @pixels.setbyte(off + 2, b)
      @pixels.setbyte(off + 3, [sa + da, 255].min)
      return
    end
    out_a = sa + da * (255 - sa) / 255
    return if out_a.zero?

    misch = ->(s, d) { (s * sa + d * da * (255 - sa) / 255) / out_a }
    @pixels.setbyte(off, misch.call(r, @pixels.getbyte(off)))
    @pixels.setbyte(off + 1, misch.call(g, @pixels.getbyte(off + 1)))
    @pixels.setbyte(off + 2, misch.call(b, @pixels.getbyte(off + 2)))
    @pixels.setbyte(off + 3, out_a)
  end

  def rgb_zu_hsv(r, g, b)
    rf = r / 255.0
    gf = g / 255.0
    bf = b / 255.0
    max = [rf, gf, bf].max
    min = [rf, gf, bf].min
    d = max - min
    h = if d.zero?
          0
        elsif max == rf
          60 * (((gf - bf) / d) % 6)
        elsif max == gf
          60 * (((bf - rf) / d) + 2)
        else
          60 * (((rf - gf) / d) + 4)
        end
    s = max.zero? ? 0 : d / max
    [h, s, max]
  end

  def hsv_zu_rgb(h, s, v)
    c = v * s
    x = c * (1 - ((h / 60.0) % 2 - 1).abs)
    m = v - c
    r, g, b = case (h / 60).floor
              when 0 then [c, x, 0]
              when 1 then [x, c, 0]
              when 2 then [0, c, x]
              when 3 then [0, x, c]
              when 4 then [x, 0, c]
              else [c, 0, x]
              end
    [((r + m) * 255).round, ((g + m) * 255).round, ((b + m) * 255).round]
  end
end

# ----------------------------------------------------------------------------
#  Sprite - ein Bitmap an einer Bildschirmposition, mit src_rect-Ausschnitt,
#  Ton, Farbe, Flash, Busch-Transparenz, Zoom, Drehung, Spiegelung.
# ----------------------------------------------------------------------------
class Sprite
  attr_accessor :bitmap, :src_rect, :x, :y, :z, :ox, :oy, :zoom_x, :zoom_y,
                :angle, :blend_type, :tone, :color, :bush_depth,
                :bush_opacity, :mirror, :visible, :viewport
  attr_reader :opacity

  # RGSS clampt die Deckkraft auf 0..255.
  def opacity=(value)
    @opacity = value.to_i.clamp(0, 255)
  end

  def initialize(viewport = nil)
    @bitmap = nil
    @src_rect = Rect.new(0, 0, 0, 0)
    @x = 0
    @y = 0
    @z = 0
    @ox = 0
    @oy = 0
    @zoom_x = 1.0
    @zoom_y = 1.0
    @angle = 0.0
    @opacity = 255
    @blend_type = 0
    @tone = Tone.new
    @color = Color.new(0, 0, 0, 0)
    @bush_depth = 0
    @bush_opacity = 128
    @mirror = false
    @visible = true
    @viewport = viewport
    @flash_color = nil
    @flash_duration = 0
    @disposed = false
    @cache_key = nil
    @cache_name = nil
    RGSSGfx.register(self)
  end

  def bitmap=(value)
    @bitmap = value
    if value && !value.disposed?
      @src_rect.set(0, 0, value.width, value.height)
    else
      @src_rect.empty
    end
    @cache_key = nil
    value
  end

  def flash(color, duration)
    @flash_color = color
    @flash_duration = duration.to_i
    @cache_key = nil
  end

  def disposed? = @disposed

  def dispose
    RGSSGfx.unregister(self)
    if @cache_name && defined?(Rune::Gfx) && Rune::Gfx.respond_to?(:forget_image)
      Rune::Gfx.forget_image(@cache_name)
    end
    @disposed = true
  end

  def width
    quelle_breite * @zoom_x.to_f
  end

  def height
    quelle_hoehe * @zoom_y.to_f
  end

  def update
    if @flash_duration > 0
      @flash_duration -= 1
      @flash_color = nil if @flash_duration.zero?
      @cache_key = nil
    end
  end

  def visible_effective?
    return false unless @visible

    @viewport.nil? || @viewport.disposed? ? true : @viewport.visible_effective?
  end

  def z_effective
    vz = @viewport && !@viewport.disposed? ? @viewport.z : 0
    @z + vz.to_f
  end

  def opacity_effective
    o = @opacity.to_f.clamp(0, 255) / 255.0
    o *= @viewport.opacity_effective if @viewport && !@viewport.disposed?
    o
  end

  def draw
    return if disposed? || !visible_effective?
    return unless @bitmap && !@bitmap.disposed?

    alpha = opacity_effective
    return if alpha <= 0.003
    return unless defined?(Rune::Gfx) && Rune::Gfx.respond_to?(:picture)

    name = zeichen_puffer
    return unless name

    Rune::Gfx.picture(name, @x - @ox * @zoom_x, @y - @oy * @zoom_y,
                      width, height, alpha, 0xFFFFFF, @angle.to_f)
  end

  private

  def quelle_breite
    return 0 unless @bitmap

    @src_rect.width.zero? ? @bitmap.width : @src_rect.width
  end

  def quelle_hoehe
    return 0 unless @bitmap

    @src_rect.height.zero? ? @bitmap.height : @src_rect.height
  end

  # Ausschnitt + Ton/Farbe/Flash/Busch/Spiegelung in einen RGBA-Puffer bauen
  # und über Rune::Gfx.image anmelden (nur bei Änderung neu hochladen).
  def zeichen_puffer
    bw = quelle_breite
    bh = quelle_hoehe
    return nil if bw <= 0 || bh <= 0

    key = [@bitmap.object_id, @bitmap.revision, @src_rect.to_a, @tone.to_a,
           @color.red, @color.green, @color.blue, @color.alpha,
           @flash_color&.red, @flash_color&.green, @flash_color&.blue, @flash_color&.alpha,
           @flash_duration, @bush_depth, @bush_opacity, @mirror]
    if key == @cache_key && @cache_name
      return @cache_name
    end

    sx = @src_rect.x
    sy = @src_rect.y
    pixels = "\x00".b * (bw * bh * 4)
    tr, tg, tb, gray = @tone.to_a
    bh.times do |y|
      bw.times do |x|
        src_x = sx + (@mirror ? bw - 1 - x : x)
        src_y = sy + y
        next if src_x < 0 || src_y < 0 || src_x >= @bitmap.width || src_y >= @bitmap.height

        s_off = (src_y * @bitmap.width + src_x) * 4
        r = @bitmap.pixels.getbyte(s_off)
        g = @bitmap.pixels.getbyte(s_off + 1)
        b = @bitmap.pixels.getbyte(s_off + 2)
        a = @bitmap.pixels.getbyte(s_off + 3)
        # Ton: additiv + Graustufe.
        if tr != 0 || tg != 0 || tb != 0 || gray != 0
          grau = (r * 0.299 + g * 0.587 + b * 0.114)
          r = (r + tr + (grau - r) * gray / 255.0).round.clamp(0, 255)
          g = (g + tg + (grau - g) * gray / 255.0).round.clamp(0, 255)
          b = (b + tb + (grau - b) * gray / 255.0).round.clamp(0, 255)
        end
        # Farbe (Sprite#color) und Flash überlagern.
        overlay = @flash_color || (@color.alpha.positive? ? @color : nil)
        if overlay
          oa = overlay.alpha.to_f / 255
          r = (r * (1 - oa) + overlay.red * oa).round
          g = (g * (1 - oa) + overlay.green * oa).round
          b = (b * (1 - oa) + overlay.blue * oa).round
        end
        # Busch: unterer Bereich wird durchscheinend.
        if @bush_depth.positive? && y >= bh - @bush_depth
          a = a * @bush_opacity / 255
        end
        t_off = (y * bw + x) * 4
        pixels.setbyte(t_off, r)
        pixels.setbyte(t_off + 1, g)
        pixels.setbyte(t_off + 2, b)
        pixels.setbyte(t_off + 3, a)
      end
    end
    @cache_name ||= "rgss_sprite_#{object_id}"
    Rune::Gfx.image(@cache_name, bw, bh, pixels) if Rune::Gfx.respond_to?(:image)
    @cache_key = key
    @cache_name
  end
end

# ----------------------------------------------------------------------------
#  Viewport - Scher-Region mit eigener z-Ebene, Farbe/Ton, sichtbar/opacity.
# ----------------------------------------------------------------------------
class Viewport
  attr_accessor :rect, :color, :tone, :z, :visible, :opacity, :ox, :oy

  def initialize(*args)
    if args[0].is_a?(Rect)
      @rect = args[0].dup
    else
      @rect = Rect.new(args[0] || 0, args[1] || 0, args[2] || 0, args[3] || 0)
    end
    @color = Color.new(0, 0, 0, 0)
    @tone = Tone.new
    @z = 0
    @visible = true
    @opacity = 255
    @ox = 0 # A8/B-3: Scroll-Offset (Spriteset_Map scrollt die Karte)
    @oy = 0
    @disposed = false
    RGSSGfx.register(self)
  end

  def disposed? = @disposed

  def dispose
    RGSSGfx.unregister(self)
    @disposed = true
  end

  def visible_effective? = @visible
  def z_effective = @z
  def opacity_effective = @opacity.to_f.clamp(0, 255) / 255.0

  # A8/B-3: RGSS-Vertrag - Spriteset_Map ruft @viewport.update jeden Frame.
  def update; end

  def draw
    return if disposed? || !@visible
    return unless defined?(Rune::Gfx) && Rune::Gfx.respond_to?(:rect)
    return unless @color.alpha.positive?

    Rune::Gfx.rect(@rect.x, @rect.y, @rect.width, @rect.height,
                   (@color.red.to_i << 16) | (@color.green.to_i << 8) | @color.blue.to_i,
                   @color.alpha.to_f / 255 * opacity_effective)
  end
end

# ----------------------------------------------------------------------------
#  Window - RGSS-Fenster: contents-Bitmap, windowskin, openness (Öffnen/Schließen),
#  pause (Warte-Pfeil), active (Cursor blinkt), cursor_rect, Deckkraft-Ebenen.
# ----------------------------------------------------------------------------
class Window
  attr_accessor :contents, :windowskin, :x, :y, :width, :height, :z, :ox, :oy,
                :opacity, :back_opacity, :contents_opacity, :openness, :pause,
                :active, :cursor_rect, :visible, :viewport

  def initialize(x = 0, y = 0, width = 0, height = 0, viewport = nil)
    @contents = nil
    @windowskin = nil
    @x = x
    @y = y
    @width = width
    @height = height
    @z = 100
    @ox = 0
    @oy = 0
    @opacity = 255
    @back_opacity = 255
    @contents_opacity = 255
    @openness = 255
    @pause = false
    @active = true
    @cursor_rect = Rect.new(0, 0, 0, 0)
    @visible = true
    @viewport = viewport
    @cursor_blink = 0
    @pause_blink = 0
    @disposed = false
    RGSSGfx.register(self)
  end

  def disposed? = @disposed

  def dispose
    RGSSGfx.unregister(self)
    @disposed = true
  end

  def open?
    @openness >= 255
  end

  def close?
    @openness <= 0
  end

  def update
    @cursor_blink = (@cursor_blink + 1) % 40
    @pause_blink = (@pause_blink + 1) % 40 if @pause
    nil
  end

  def visible_effective?
    return false unless @visible

    @viewport.nil? || @viewport.disposed? ? true : @viewport.visible_effective?
  end

  def z_effective
    vz = @viewport && !@viewport.disposed? ? @viewport.z : 0
    @z + vz.to_f
  end

  def opacity_effective
    o = @opacity.to_f.clamp(0, 255) / 255.0
    o *= @viewport.opacity_effective if @viewport && !@viewport.disposed?
    o
  end

  def draw
    return if disposed? || !visible_effective? || close?

    alpha = opacity_effective
    return if alpha <= 0.003
    return unless defined?(Rune::Gfx) && Rune::Gfx.respond_to?(:rect)

    # Öffnen/Schließen: Höhe um die Mitte skalieren.
    faktor = @openness.to_f / 255
    h = @height * faktor
    y = @y + (@height - h) / 2
    # Hintergrund + Rahmen.
    if @back_opacity.positive?
      Rune::Gfx.rect(@x, y, @width, h, 0x101820,
                     alpha * @back_opacity / 255.0 * faktor)
      Rune::Gfx.rect(@x, y, @width, 2, 0x59D8FF, alpha * faktor)
      Rune::Gfx.rect(@x, y + h - 2, @width, 2, 0x59D8FF, alpha * faktor)
    end
    return if faktor < 1.0   # Inhalt erst bei ganz geöffnetem Fenster

    # Inhalt (contents) mit Scroll-Offset ox/oy.
    if @contents && !@contents.disposed? && @contents_opacity.positive? &&
       Rune::Gfx.respond_to?(:picture)
      name = "rgss_window_#{object_id}"
      Rune::Gfx.image(name, @contents.width, @contents.height, @contents.pixels)
      Rune::Gfx.picture(name, @x + 16 - @ox, @y + 16 - @oy,
                        @contents.width, @contents.height,
                        alpha * @contents_opacity / 255.0, 0xFFFFFF, 0)
    end
    # Cursor.
    if @active && @cursor_rect.width.positive? && @cursor_blink < 30
      Rune::Gfx.rect(@x + 16 + @cursor_rect.x, @y + 16 + @cursor_rect.y,
                     @cursor_rect.width, @cursor_rect.height, 0x59D8FF, 0.3 * alpha)
    end
    # Warte-Pfeil.
    if @pause && @pause_blink < 20
      Rune::Gfx.rect(@x + @width / 2 - 6, @y + @height - 12, 12, 8, 0xFFFFFF, alpha)
    end
  end
end

# ----------------------------------------------------------------------------
#  Window_Base - gemeinsame Basis aller Spielfenster (XP 029). Das Defaultscript
#  029 ergänzt initialize (windowskin), die Textfarben und die draw_actor_*-
#  Helfer; hier steht die Klasse mit dem richtigen Obertyp, damit die XP-Skripte
#  sie öffnen können. Eigenständig verhält sie sich wie Window.
# ----------------------------------------------------------------------------
class Window_Base < Window
end

# ----------------------------------------------------------------------------
#  Window_Selectable - Auswahlfenster mit Index, Cursor, Scrollen (top_row),
#  item_max/column_max. XP-Hierarchie: Window_Selectable < Window_Base < Window.
#  Die XP-Defaultscripts (030) verfeinern diese Klasse; hier steht der tragfähige
#  Grundvertrag für den eigenständigen Betrieb.
# ----------------------------------------------------------------------------
class Window_Selectable < Window_Base
  attr_reader :index, :help_window
  attr_accessor :item_max, :column_max

  def initialize(x = 0, y = 0, width = 0, height = 0, viewport = nil)
    super
    @item_max = 1
    @column_max = 1
    @index = -1
    @help_window = nil
  end

  def index=(index)
    @index = index
    update_help if @active && @help_window
    update_cursor_rect
    @index
  end

  def help_window=(window)
    @help_window = window
    update_help if @active && @help_window
    @help_window
  end

  def row_max
    (@item_max + @column_max - 1) / @column_max
  end

  def top_row
    @oy / 32
  end

  def top_row=(row)
    row = 0 if row < 0
    row = row_max - 1 if row > row_max - 1
    @oy = row * 32
  end

  def page_row_max
    (@height - 32) / 32
  end

  def page_item_max
    page_row_max * @column_max
  end

  def update_cursor_rect
    if @index < 0
      @cursor_rect.empty
      return
    end
    row = @index / @column_max
    self.top_row = row if row < top_row
    self.top_row = row - (page_row_max - 1) if row > top_row + (page_row_max - 1)
    cursor_width = @width / @column_max - 32
    x = @index % @column_max * (cursor_width + 32)
    y = @index / @column_max * 32 - @oy
    @cursor_rect.set(x, y, cursor_width, 32)
  end

  def update_help
    @help_window.set_text('') if @help_window.respond_to?(:set_text)
  end

  def cursor_down(wrap = true)
    return unless @item_max.positive?

    if @index < @item_max - @column_max
      self.index = @index + @column_max
    elsif wrap
      self.index = @index % @column_max
    end
  end

  def cursor_up(wrap = true)
    return unless @item_max.positive?

    if @index >= @column_max
      self.index = @index - @column_max
    elsif wrap
      self.index = @index + (@item_max - 1) / @column_max * @column_max
      self.index = @item_max - 1 if @index > @item_max - 1
    end
  end

  def cursor_left(wrap = true)
    return unless @column_max >= 2

    if @index > 0
      self.index = @index - 1
    elsif wrap
      self.index = @item_max - 1
    end
  end

  def cursor_right(wrap = true)
    return unless @column_max >= 2

    if @index < @item_max - 1
      self.index = @index + 1
    elsif wrap
      self.index = 0
    end
  end

  def cursor_pagedown
    return unless top_row + page_row_max < row_max

    self.top_row += page_row_max
    self.index = [@index + page_item_max, @item_max - 1].min
  end

  def cursor_pageup
    return unless top_row.positive?

    self.top_row -= page_row_max
    self.index = [@index - page_item_max, 0].max
  end

  def update
    super
    return unless @active && @item_max.positive? && @index >= 0

    if Input.trigger?(Input::DOWN)
      cursor_down
    elsif Input.trigger?(Input::UP)
      cursor_up
    elsif Input.trigger?(Input::RIGHT)
      cursor_right
    elsif Input.trigger?(Input::LEFT)
      cursor_left
    end
  end
end

# ----------------------------------------------------------------------------
#  Plane - scrollende, gekachelte Bild-Ebene (Hintergrund/Panorama/Nebel).
# ----------------------------------------------------------------------------
class Plane
  attr_accessor :bitmap, :z, :opacity, :blend_type, :tone, :color, :zoom_x,
                :zoom_y, :ox, :oy, :visible, :viewport

  def initialize(viewport = nil)
    @bitmap = nil
    @z = 0
    @opacity = 255
    @blend_type = 0
    @tone = Tone.new
    @color = Color.new(0, 0, 0, 0)
    @zoom_x = 1.0
    @zoom_y = 1.0
    @ox = 0
    @oy = 0
    @visible = true
    @viewport = viewport
    @disposed = false
    RGSSGfx.register(self)
  end

  def disposed? = @disposed

  def dispose
    RGSSGfx.unregister(self)
    @disposed = true
  end

  def visible_effective?
    return false unless @visible

    @viewport.nil? || @viewport.disposed? ? true : @viewport.visible_effective?
  end

  def z_effective
    vz = @viewport && !@viewport.disposed? ? @viewport.z : 0
    @z + vz.to_f
  end

  def opacity_effective
    o = @opacity.to_f.clamp(0, 255) / 255.0
    o *= @viewport.opacity_effective if @viewport && !@viewport.disposed?
    o
  end

  def draw
    return if disposed? || !visible_effective?
    return unless @bitmap && !@bitmap.disposed?
    return unless defined?(Rune::Gfx) && Rune::Gfx.respond_to?(:picture)

    alpha = opacity_effective
    return if alpha <= 0.003

    name = "rgss_plane_#{object_id}"
    Rune::Gfx.image(name, @bitmap.width, @bitmap.height, @bitmap.pixels)
    bw = @bitmap.width * @zoom_x
    bh = @bitmap.height * @zoom_y
    return if bw <= 0 || bh <= 0

    sw = defined?(Rune::Window) ? Rune::Window.width : 640
    sh = defined?(Rune::Window) ? Rune::Window.height : 480
    start_x = -(@ox % bw)
    start_y = -(@oy % bh)
    y = start_y
    while y < sh
      x = start_x
      while x < sw
        Rune::Gfx.picture(name, x, y, bw, bh, alpha, 0xFFFFFF, 0)
        x += bw
      end
      y += bh
    end
  end
end

# ----------------------------------------------------------------------------
#  Tilemap - RGSS-Vertrag für Kachel-Ebenen. Rune3D zeichnet das Gelände in 3D
#  (A10); diese Klasse hält die Felder, damit Tilemap-Skripte laufen, und
#  delegiert das Zeichnen an das 3D-Terrain (hier bewusst kein 2D-Raster).
# ----------------------------------------------------------------------------
class Tilemap
  attr_accessor :tileset, :autotiles, :map_data, :flash_data, :priorities,
                :visible, :ox, :oy, :viewport

  def initialize(viewport = nil)
    @tileset = nil
    @autotiles = Array.new(7)
    @map_data = nil
    @flash_data = nil
    @priorities = nil
    @visible = true
    @ox = 0
    @oy = 0
    @viewport = viewport
    @disposed = false
    RGSSGfx.register(self)
  end

  def disposed? = @disposed

  def dispose
    RGSSGfx.unregister(self)
    @disposed = true
  end

  def visible_effective? = @visible
  def z_effective = 0
  def opacity_effective = 1.0

  # Das 3D-Terrain wird von der Engine gezeichnet; kein 2D-Kachelraster (A10).
  def draw; end
  def update; end
end

# ----------------------------------------------------------------------------
#  RPG::Cache - Bitmap-Cache für die Graphics/*-Ordner (XP). Fehlende Dateien
#  liefern ein leeres Bitmap, damit Skripte nicht abstürzen. hue_change wird
#  pro (Name, Hue) gecacht wie in RGSS.
# ----------------------------------------------------------------------------
module RPG
  module Cache
    @cache = {}

    class << self
      def load_bitmap(folder, filename, hue = 0)
        key = "#{folder}/#{filename}/#{hue}"
        # S8: XP Spriteset_Map#dispose entsorgt das Tileset-Bitmap, das aus
        # diesem Cache kommt. Nach Kampf -> Karte würde der Cache sonst ein
        # bereits entsorgtes Bitmap zurückgeben - dann neu aufbauen.
        zwischengespeichert = @cache[key]
        return zwischengespeichert if zwischengespeichert && !zwischengespeichert.disposed?

        bitmap = nil
        unless filename.to_s.empty?
          begin
            bitmap = Bitmap.new(File.join(folder, "#{filename}.png"))
          rescue StandardError
            bitmap = nil
          end
        end
        bitmap ||= Bitmap.new(32, 32)
        bitmap.hue_change(hue) if hue != 0
        @cache[key] = bitmap
        bitmap
      end

      def clear
        @cache.each_value { |b| b.dispose unless b.disposed? }
        @cache = {}
      end

      def animation(filename, hue = 0) = load_bitmap('Graphics/Animations', filename, hue)
      def autotile(filename, hue = 0) = load_bitmap('Graphics/Autotiles', filename, hue)
      def battler(filename, hue = 0) = load_bitmap('Graphics/Battlers', filename, hue)
      def character(filename, hue = 0) = load_bitmap('Graphics/Characters', filename, hue)
      def fog(filename, hue = 0) = load_bitmap('Graphics/Fogs', filename, hue)
      def gameover(filename) = load_bitmap('Graphics/Gameovers', filename)
      def icon(filename) = load_bitmap('Graphics/Icons', filename)
      def panorama(filename, hue = 0) = load_bitmap('Graphics/Panoramas', filename, hue)
      def picture(filename) = load_bitmap('Graphics/Pictures', filename)
      def tileset(filename) = load_bitmap('Graphics/Tilesets', filename)
      def title(filename) = load_bitmap('Graphics/Titles', filename)
      def windowskin(filename) = load_bitmap('Graphics/Windowskins', filename)
      def battleback(filename) = load_bitmap('Graphics/Battlebacks', filename)
      def face(filename) = load_bitmap('Graphics/Faces', filename)

      # XP: RPG::Cache.tile(tileset_name, tile_id, hue) -> 32x32-Kachel.
      def tile(tileset_name, tile_id, hue = 0)
        key = "tile/#{tileset_name}/#{tile_id}/#{hue}"
        return @cache[key] if @cache.key?(key)

        tileset = load_bitmap('Graphics/Tilesets', tileset_name, hue)
        bitmap = Bitmap.new(32, 32)
        if tile_id >= 384
          src = Rect.new((tile_id - 384) % 8 * 32, (tile_id - 384) / 8 * 32, 32, 32)
          bitmap.blt(0, 0, tileset, src)
        end
        @cache[key] = bitmap
        bitmap
      end
    end
  end

  # --------------------------------------------------------------------------
  #  RPG::Sprite - Basis für Sprite_Character/Sprite_Battler mit den XP-Effekten
  #  (whiten/appear/escape/collapse/blink/flash/damage/animation). Die Effekt-
  #  Dauern folgen RGSS1; damage/animation erzeugen Hilfssprites.
  # --------------------------------------------------------------------------
  class Sprite < ::Sprite
    def initialize(viewport = nil)
      super(viewport)
      @_whiten_duration = 0
      @_appear_duration = 0
      @_escape_duration = 0
      @_collapse_duration = 0
      @_damage_duration = 0
      @_animation_duration = 0
      @_blink = false
      @_damage_sprite = nil
    end

    def dispose
      dispose_damage
      super
    end

    def whiten
      self.color = Color.new(255, 255, 255, 0)
      @_whiten_duration = 16
      @_appear_duration = 0
      @_escape_duration = 0
      @_collapse_duration = 0
    end

    def appear
      self.opacity = 0
      @_appear_duration = 16
      @_whiten_duration = 0
      @_escape_duration = 0
      @_collapse_duration = 0
    end

    def escape
      @_escape_duration = 32
      @_whiten_duration = 0
      @_appear_duration = 0
      @_collapse_duration = 0
    end

    def collapse
      self.blend_type = 1
      self.color = Color.new(255, 64, 64, 255)
      self.opacity = 255
      @_collapse_duration = 48
      @_whiten_duration = 0
      @_appear_duration = 0
      @_escape_duration = 0
    end

    def blink_on
      @_blink = true
    end

    def blink_off
      @_blink = false
      self.visible = true
    end

    def effect?
      @_whiten_duration.positive? || @_appear_duration.positive? ||
        @_escape_duration.positive? || @_collapse_duration.positive? ||
        @_damage_duration.positive? || @_animation_duration.positive?
    end

    def damage(value, critical)
      dispose_damage
      text = value.is_a?(Numeric) ? value.abs.to_s : value.to_s
      bitmap = Bitmap.new(160, 48)
      bitmap.font.name = 'Arial'
      bitmap.font.size = 32
      bitmap.font.color = Color.new(255, 255, 255, 255)
      bitmap.draw_text(0, 0, 160, 36, text, 1)
      @_damage_sprite = ::Sprite.new(viewport)
      @_damage_sprite.bitmap = bitmap
      @_damage_sprite.x = x
      @_damage_sprite.y = y - height / 2
      @_damage_sprite.z = 3000
      @_damage_duration = 40
    end

    def animation(animation, hit)
      @_animation = animation
      @_animation_hit = hit
      @_animation_duration = animation ? animation.frame_max * 4 + 1 : 0
    end

    def update
      super
      if @_whiten_duration.positive?
        @_whiten_duration -= 1
        self.color.alpha = 128 - (16 - @_whiten_duration) * 8
      end
      if @_appear_duration.positive?
        @_appear_duration -= 1
        self.opacity = (16 - @_appear_duration) * 16
      end
      if @_escape_duration.positive?
        @_escape_duration -= 1
        self.opacity = 255 - (32 - @_escape_duration) * 8
      end
      if @_collapse_duration.positive?
        @_collapse_duration -= 1
        self.opacity = 255 - (48 - @_collapse_duration) * 6
      end
      if @_damage_duration.positive?
        @_damage_duration -= 1
        if @_damage_sprite
          @_damage_sprite.y -= 2 if @_damage_duration > 20
          @_damage_sprite.opacity = @_damage_duration * 12 if @_damage_duration < 20
        end
        dispose_damage if @_damage_duration.zero?
      end
      if @_animation_duration.positive?
        @_animation_duration -= 1
      end
      self.visible = !@_blink || (@_blink && (Graphics.frame_count / 4) % 2 == 0) if @_blink
    end

    private

    def dispose_damage
      if @_damage_sprite
        @_damage_sprite.bitmap.dispose unless @_damage_sprite.bitmap.disposed?
        @_damage_sprite.dispose
        @_damage_sprite = nil
      end
      @_damage_duration = 0
    end
  end

  # --------------------------------------------------------------------------
  #  RPG::Weather - Wetter-Sprite. Rune3D zeichnet Wetter in 3D über die Engine
  #  (Rune::Weather/Gfx); diese Klasse hält den RGSS-Vertrag und delegiert.
  # --------------------------------------------------------------------------
  class Weather
    attr_accessor :type, :max, :ox, :oy, :viewport

    def initialize(viewport = nil)
      @viewport = viewport
      @type = 0
      @max = 0
      @ox = 0
      @oy = 0
      @_wetter_name = nil
      @_wetter_intensitaet = nil
    end

    def dispose; end

    # XP: Spriteset_Map ruft das jeden Frame auf. Die Engine zeichnet Wetter in
    # 3D (::Weather); hier nur bei Änderung neu setzen, denn Weather.set löscht
    # die Tropfen und protokolliert. XP weather_max = (power+1)*4 (power 0..9),
    # die Engine-Intensität läuft 0..10 -> max/4.
    def update
      return unless defined?(::Weather) && ::Weather.respond_to?(:set)

      name = case @type
             when 1 then 'regen'
             when 2, 3 then 'schnee'
             else 'kein'
             end
      intensitaet = (@max.to_f / 4).clamp(0, 10)
      return if name == @_wetter_name &&
                (intensitaet - @_wetter_intensitaet.to_f).abs < 0.5

      ::Weather.set(name, intensitaet)
      @_wetter_name = name
      @_wetter_intensitaet = intensitaet
    end
  end
end

# ============================================================================
#  Graphics-Erweiterung (das Modul selbst steht in rgss.rb): Szene-Schleife
#  ($scene) und das gemeinsame Zeichnen aller RGSS-Objekte.
# ============================================================================
module Graphics
  class << self
    attr_accessor :scene
  end

  def self.scene_update
    if defined?(Scripts) && Scripts.respond_to?(:main_active?) && Scripts.main_active?
      return
    end
    return unless $scene

    $scene.main if $scene.respond_to?(:main)
  rescue StandardError => e
    Rune::Log.error("RGSS-Szene: #{e.class}: #{e.message}")
    Issues.report('RGSS', "Szenen-Fehler: #{e.message}", severity: 'error')
    $scene = nil
  end

  def self.draw
    RGSSGfx.sorted.each(&:draw)
  end

  def self.scene_reset!
    RGSSGfx.reset!
    $scene = nil
  end
end
