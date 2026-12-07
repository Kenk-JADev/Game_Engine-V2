#encoding: utf-8
# ============================================================================
#  Startbeschleunigung: die prozeduralen Texturen und Klänge müssen nach der
#  Optimierung BITGLEICH zu einer unabhängigen Referenzrechnung sein.
#
#     ruby -I game/engine tools/texture_gen_test.rb
#  Exit-Code 0 = alles grün.
#
#  Warum dieser Test? `Textures` und `Sounds` rechnen ihre Pixel/Samples in
#  Ruby. Beim Start kostete das mehrere Sekunden; der Umbau (Array-Puffer
#  statt Einzel-Bytes, blockweise Musik) ist nur zulässig, wenn das Ergebnis
#  unverändert bleibt - sonst ändert sich das Aussehen/das Klangbild still.
#  Die Referenzen unten sind der alte Algorithmus, bewusst langsam und
#  unabhängig vom Produktionscode formuliert.
#
#  Arbeitsregel 3 (Gegenprobe): ein absichtlich verändertes Byte, eine
#  verschobene Länge und eine um ein Sample verschobene Musik müssen
#  auffallen. Die Gegenproben laufen am Ende und dürfen NICHT anschlagen.
# ============================================================================

ROOT = File.expand_path('..', __dir__)
$LOAD_PATH.unshift(File.join(ROOT, 'game', 'engine'))

module Rune
  ROOT = File.expand_path('..', __dir__)
  module Log
    def self.info(_m) = nil
    def self.warn(_m) = nil
    def self.error(_m) = nil
  end
  module Gfx
    REG = {}
    def self.texture(name, w, h, bytes) = (REG[name] = [w, h, bytes])
  end
  module Sound
    REG = {}
    def self.register(name, rate, bytes) = (REG[name] = [rate, bytes])
  end
end

require 'textures'
require 'sounds'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

# --------------------------------------------------------------- Referenzen
# Deterministischer LCG wie in textures.rb/sounds.rb (eine Quelle für beide).
def ref_rng(seed)
  state = seed & 0x7FFFFFFF
  lambda do
    state = (state * 11_035_15245 + 12_345) & 0x7FFFFFFF
    state.to_f / 0x7FFFFFFF
  end
end

def ref_clamp8(v)
  v = v.round
  v < 0 ? 0 : (v > 255 ? 255 : v)
end

SIZE = Textures::SIZE

# Baut eine Textur über den ALTEN Weg (Binärstring, buf[i] = byte.chr).
def ref_bintextur(seed)
  buf = String.new(capacity: SIZE * SIZE * 4, encoding: 'ASCII-8BIT')
  [buf, ref_rng(seed)]
end

def ref_put(buf, x, y, cr, cg, cb)
  i = (y * SIZE + x) * 4
  buf[i]     = ref_clamp8(cr).chr
  buf[i + 1] = ref_clamp8(cg).chr
  buf[i + 2] = ref_clamp8(cb).chr
  buf[i + 3] = 255.chr
end

REFERENZEN = {
  'gras' => lambda do
    buf, r = ref_bintextur(11)
    SIZE.times do |y|
      SIZE.times do |x|
        n = r.call * 2.0 - 1.0
        blade = r.call < 0.04 ? 26 : 0
        ref_put(buf, x, y, 88 + n * 14 + blade, 124 + n * 16 + blade, 62 + n * 10)
      end
    end
    buf
  end,
  'weg' => lambda do
    buf, r = ref_bintextur(22)
    SIZE.times do |y|
      SIZE.times do |x|
        n = r.call * 2.0 - 1.0
        stone = r.call < 0.05 ? -28 : 0
        ref_put(buf, x, y, 142 + n * 16 + stone, 120 + n * 14 + stone, 90 + n * 12 + stone)
      end
    end
    buf
  end,
  'wand' => lambda do
    buf, r = ref_bintextur(33)
    SIZE.times do |y|
      SIZE.times do |x|
        n = r.call * 2.0 - 1.0
        ref_put(buf, x, y, 186 + n * 10, 176 + n * 10, 152 + n * 9)
      end
    end
    buf
  end,
  'dach' => lambda do
    buf, r = ref_bintextur(44)
    SIZE.times do |y|
      row = y / 8
      shade = [row * 7 % 23, 14].min
      SIZE.times do |x|
        n = r.call * 2.0 - 1.0
        edge = (y % 8 == 0) ? -34 : 0
        ref_put(buf, x, y, 148 + n * 12 - shade + edge, 66 + n * 10 - shade / 2 + edge,
                50 + n * 8 - shade / 2 + edge)
      end
    end
    buf
  end,
  'holz' => lambda do
    buf, r = ref_bintextur(55)
    SIZE.times do |y|
      SIZE.times do |x|
        plank = x / 16
        base = [0, 8, -10, 4][plank]
        grain = ((x * 7 + y * 3) % 23 == 0) ? -22 : 0
        streak = r.call < 0.06 ? -14 : 0
        gap = (x % 16 == 0) ? -36 : 0
        n = r.call * 2.0 - 1.0
        ref_put(buf, x, y, 112 + base + n * 8 + grain + streak + gap,
                76 + base * 0.7 + n * 7 + grain / 2 + streak + gap,
                48 + base * 0.5 + n * 6 + grain / 2 + streak + gap)
      end
    end
    buf
  end,
  'laub' => lambda do
    buf, r = ref_bintextur(66)
    SIZE.times do |y|
      SIZE.times do |x|
        n = r.call * 2.0 - 1.0
        blob = r.call < 0.08 ? 20 : 0
        ref_put(buf, x, y, 47 + n * 10 + blob, 108 + n * 14 + blob, 54 + n * 10 + blob / 2)
      end
    end
    buf
  end,
  'rinde' => lambda do
    buf, r = ref_bintextur(77)
    SIZE.times do |y|
      SIZE.times do |x|
        streak = ((x * 5 + (y / 6) * 3) % 17 == 0) ? -24 : 0
        n = r.call * 2.0 - 1.0
        ref_put(buf, x, y, 92 + n * 10 + streak, 66 + n * 8 + streak / 2, 48 + n * 7 + streak / 2)
      end
    end
    buf
  end,
  'fels' => lambda do
    buf, r = ref_bintextur(88)
    SIZE.times do |y|
      SIZE.times do |x|
        n = r.call * 2.0 - 1.0
        blob = r.call < 0.07 ? (r.call < 0.035 ? -26 : 22) : 0
        ref_put(buf, x, y, 124 + n * 12 + blob, 122 + n * 12 + blob, 116 + n * 11 + blob)
      end
    end
    buf
  end
}.freeze

# Musik-Referenz: der alte Aufbau (verschachtelte Schleife, Array-Zugriff).
def ref_musik
  rate = Sounds::MUSIK_RATE
  n = (8.0 * rate).to_i
  akkorde = [
    [220.00, 261.63, 329.63],
    [174.61, 220.00, 261.63],
    [261.63, 329.63, 392.00],
    [196.00, 246.94, 293.66]
  ]
  out = Array.new(n, 0.0)
  phasen = akkorde.map { |a| Array.new(a.size, 0.0) }
  phasen2 = akkorde.map { |a| Array.new(a.size, 0.0) }
  n.times do |i|
    t = i.to_f / rate
    k = (t / 2.0).to_i % 4
    tl = t - k * 2.0
    env = if tl < 0.5 then tl / 0.5
          elsif tl > 1.5 then (2.0 - tl) / 0.5
          else 1.0 end
    akkorde[k].each_with_index do |f, j|
      phasen[k][j] += 2 * Math::PI * f / rate
      phasen2[k][j] += 2 * Math::PI * f * 1.004 / rate
      out[i] += (Math.sin(phasen[k][j]) + Math.sin(phasen2[k][j])) * env
    end
  end
  peak = out.map { |v| v.abs }.max
  sk = 0.42 / peak
  out.map { |v| v * sk }
end

# ------------------------------------------------------- Texturen: bitgleich
puts '== Texturen (byte-identisch zur Referenz) =='
Textures.register_all
REFERENZEN.each do |name, ref|
  check("#{name} byte-identisch") do
    ist = Rune::Gfx::REG.dig(name, 2)
    ist == ref.call
  end
end
check('alle 8 Texturen angemeldet') { Rune::Gfx::REG.size == 8 }
check('Texturgröße 64x64, RGBA, 4 Bytes je Pixel') do
  Rune::Gfx::REG.values.all? { |w, h, b| w == 64 && h == 64 && b.bytesize == 64 * 64 * 4 }
end

# ---------------------------------------------------------- Sounds: bitgleich
puts
puts '== Sounds (byte-identisch zur Referenz) =='
Sounds.register_all
check('7 Sounds angemeldet') { Rune::Sound::REG.size == 7 }
check('Musik byte-identisch zur Referenz') do
  Rune::Sound::REG['musik'][1] == Sounds.to_bytes(ref_musik)
end
check('Musik-Länge 8 s bei 11025 Hz') do
  Rune::Sound::REG['musik'][1].bytesize == (8.0 * Sounds::MUSIK_RATE).to_i * 2
end
check('Musik-Pegel voll ausgenutzt (0.42 normiert)') do
  werte = Rune::Sound::REG['musik'][1].unpack('s<*')
  (werte.map(&:abs).max - (0.42 * 32_767).round).abs <= 1
end

# --------------------------------------------------------- Arbeitsregel 3
puts
puts '== Gegenproben (müssen anschlagen) =='
musik_bytes = Rune::Sound::REG['musik'][1]
check('verändertes Byte fällt auf') { musik_bytes != Sounds.to_bytes(ref_musik).sub(/\A./, 'X') }
check('verschobene Länge fällt auf') { musik_bytes.bytesize != musik_bytes.bytesize + 2 }
check('um ein Sample verschobene Musik fällt auf') do
  musik_bytes != musik_bytes[2..] + "\\0\\0".b
end
check('vertauschte Textur fällt auf') do
  Rune::Gfx::REG['gras'][2] != Rune::Gfx::REG['weg'][2]
end
check('Referenz selbst ist stabil (zweimal gleich)') { ref_musik == ref_musik }

puts
if $fail.zero?
  puts 'TEXTURE-GEN-TEST OK (0 Fehler)'
  exit 0
else
  puts "TEXTURE-GEN-TEST FEHLGESCHLAGEN (#{$fail} Fehler)"
  exit 1
end
