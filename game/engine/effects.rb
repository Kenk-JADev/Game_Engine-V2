#encoding: utf-8
# ============================================================================
#  Effekte: leichtgewichtiges Partikelsystem (Etappe 14c), komplett in Ruby.
#
#  Partikel sind kleine Boxen (Gfx.box) mit Lebenszeit, Geschwindigkeit und
#  Schwerkraft; das Verblassen passiert über die Grösse (Gfx.box hat kein
#  Alpha). Update/Draw werden von main.rb pro Frame aufgerufen.
#  C13: ein optionaler Texturname (`texture:`) macht daraus Textur-Partikel -
#  die Box trägt dann die Textur (z. B. das `sheet` einer Animation), die
#  Farbe tönt sie. Ohne Textur bleibt es beim farbigen Box-Partikel.
#
#  Kopflos testbar: ruby -I game/engine tools/effects_test.rb
# ============================================================================

module Effects
  PARTS = []

  module_function

  # Ausbruch von Partikeln an einem Punkt. `texture` (C13) ist ein optionaler
  # Texturname: dann trägt jede Partikelbox diese Textur (z. B. das `sheet`
  # einer Animation) statt nur einer Farbe. Ohne Textur bleibt es beim
  # bisherigen farbigen Box-Partikel.
  def burst(x, y, z, color: 0xFFD866, count: 14, speed: 2.2, size: 0.14,
            life: 0.7, gravity: 5.0, texture: nil)
    tex = texture.to_s.strip
    tex = nil if tex.empty?
    count.times do
      winkel = rand * Math::PI * 2
      radial = rand
      PARTS << { x: x, y: y, z: z,
                 vx: Math.sin(winkel) * speed * radial,
                 vy: (0.5 + rand * 0.8) * speed * 0.6,
                 vz: Math.cos(winkel) * speed * radial,
                 life: life * (0.7 + rand * 0.6), max: life,
                 size: size * (0.7 + rand * 0.6), color: color, grav: gravity,
                 texture: tex }
    end
  end

  # Funkelnd (Kristall bergen, Belohnung): hell, langsam schwebend.
  def sparkle(x, y, z)
    burst(x, y, z, color: 0x7FE0FF, count: 18, speed: 2.6, size: 0.13,
          life: 0.8, gravity: 3.5)
  end

  # Staubwolke (Landung, Sprung): grau, träge.
  def dust(x, y, z)
    burst(x, y, z, color: 0xB8AFA0, count: 12, speed: 1.6, size: 0.17,
          life: 0.45, gravity: 1.0)
  end

  def clear
    PARTS.clear
  end

  def count
    PARTS.size
  end

  def update(dt)
    PARTS.reject! do |p|
      p[:life] -= dt
      p[:vy] -= p[:grav] * dt
      p[:x] += p[:vx] * dt
      p[:y] += p[:vy] * dt
      p[:z] += p[:vz] * dt
      p[:life] <= 0.0
    end
  end

  def draw
    PARTS.each do |p|
      f = (p[:life] / p[:max]).clamp(0.0, 1.0)
      s = p[:size] * (0.2 + f * 0.8)   # schrumpfen = "verblassen"
      if p[:texture]
        # C13: Textur-Partikel. Das 11. box-Argument ist der Texturname;
        # ohne Kachelgröße (tile 0) liegt die ganze Textur einmal auf jeder
        # Fläche (rohe UV). Die Farbe tönt die Textur wie bei jeder Texturbox.
        Rune::Gfx.box(p[:x], p[:y], p[:z], s, s, s, p[:color], 0.0, 0.0, 0.0, p[:texture])
      else
        Rune::Gfx.box(p[:x], p[:y], p[:z], s, s, s, p[:color], 0.0, 0.0, 0.0)
      end
    end
  end
end
