#encoding: utf-8
# ============================================================================
#  Prozedurale Sounds (wie die Texturen komplett im Code erzeugt): 16 Bit
#  mono bei 44100 Hz, als Byte-String an die Engine gemeldet.
#
#  Rune::Sound.register(name, rate, bytes) - play(name, volume) startet sie.
#  Kopflos testbar: ruby -I game/engine tools/sound_test.rb
# ============================================================================

module Sounds
  RATE = 44_100
  MUSIK_RATE = 11_025   # Musik wird in Viertel-Auflösung erzeugt und von
                        # der Engine linear auf 44100 Hz hochgesampelt
  module_function

  # Deterministischer Rausch-Generator (gleicher LCG wie in textures.rb).
  def lcg(seed)
    s = seed
    -> { s = (s * 1103515245 + 12345) & 0x7FFFFFFF; s / 2147483647.0 - 0.5 }
  end

  # Sinus mit Hüllkurve (attack/decay in Sekunden).
  #
  # Die Schleife rechnet mit lokalen Variablen und `while` statt mit
  # `n.times` und einem Block: das ist beim Start deutlich schneller
  # (tools/texture_gen_test.rb prüft die Bytes gegen die alte Rechnung).
  def ton(freq, seconds, vol: 0.8, attack: 0.005, decay: nil, slide: 0.0)
    n = (seconds * RATE).to_i
    decay ||= seconds
    out = Array.new(n)
    phase = 0.0
    rate = RATE.to_f
    tau = 2 * Math::PI
    i = 0
    while i < n
      t = i / rate
      phase += tau * (freq + slide * (t / seconds)) / rate
      env = t < attack ? t / attack : 1.0 - (t - attack) / decay
      env = 0.0 if env < 0.0
      out[i] = Math.sin(phase) * vol * env
      i += 1
    end
    out
  end

  # Rauschen mit Tiefpass (gleitender Mittelwert) und Abkling-Hüllkurve.
  def rauschen(seconds, vol: 0.5, decay: nil, glatt: 6, seed: 1234)
    n = (seconds * RATE).to_i
    decay ||= seconds
    rnd = lcg(seed)
    out = Array.new(n) { rnd.call }
    # Einfacher Tiefpass: über glatt Nachbarn mitteln (gleiche Rechnung wie
    # früher, nur mit lokalen Variablen und while-Schleifen).
    geg = Array.new(n, 0.0)
    sum = 0.0
    rate = RATE.to_f
    i = 0
    while i < n
      sum += out[i]
      sum -= out[i - glatt] if i >= glatt
      geg[i] = sum / (i + 1 < glatt ? i + 1 : glatt)
      i += 1
    end
    i = 0
    while i < n
      t = i / rate
      env = 1.0 - t / decay
      env = 0.0 if env < 0.0
      geg[i] = geg[i] * env * 8.0 * vol
      i += 1
    end
    geg
  end

  def mix(*parts)
    n = 0
    parts.each { |p| n = p.size if p.size > n }
    out = Array.new(n, 0.0)
    parts.each do |p|
      i = 0
      m = p.size
      while i < m
        out[i] += p[i]
        i += 1
      end
    end
    out
  end

  def versatz(part, seconds)
    [0.0] * (seconds * RATE).to_i + part
  end

  def to_bytes(samples)
    n = samples.size
    out = Array.new(n)
    i = 0
    while i < n
      v = samples[i]
      v = 32767.0 if v > 32767.0
      v = -32768.0 if v < -32768.0
      out[i] = (v * 32767).round
      i += 1
    end
    out.pack('v*')
  end

  # Musik: 8 s Akkord-Loop (Am-F-C-G) mit zwei leicht verstimmten Sinus je Ton.
  #
  # Klanggleich zum früheren Aufbau (gleiche Phasen, gleiche Reihenfolge der
  # Additionen), aber blockweise statt über eine verschachtelte Schleife mit
  # Array-Zugriff je Abtastwert: die Phasen laufen als lokale Variablen
  # weiter, die Schrittweiten stehen vorher fest. Das war mit ~1,5 s der
  # teuerste Posten des ganzen Starts (7 936 Blöcke x 6 Sinus).
  # Gegenprobe: tools/texture_gen_test.rb prüft die Bytes gegen eine
  # Referenzrechnung, tools/sound_test.rb Dauer und Pegel.
  AKKORDE = [
    [220.00, 261.63, 329.63],   # Am
    [174.61, 220.00, 261.63],   # F
    [261.63, 329.63, 392.00],   # C
    [196.00, 246.94, 293.66],   # G
  ].freeze

  def musik
    rate = MUSIK_RATE
    n = (8.0 * rate).to_i
    block = (2.0 * rate).to_i        # ein Akkord dauert 2 s
    out = Array.new(n, 0.0)
    (0...AKKORDE.size).each do |k|
      tone = AKKORDE[k]
      d1 = 2 * Math::PI * tone[0] / rate
      d2 = 2 * Math::PI * tone[0] * 1.004 / rate
      e1 = 2 * Math::PI * tone[1] / rate
      e2 = 2 * Math::PI * tone[1] * 1.004 / rate
      g1 = 2 * Math::PI * tone[2] / rate
      g2 = 2 * Math::PI * tone[2] * 1.004 / rate
      p1 = p2 = q1 = q2 = r1 = r2 = 0.0
      basis = k * block
      block.times do |m|
        tl = m.to_f / rate
        env = if tl < 0.5 then tl / 0.5
              elsif tl > 1.5 then (2.0 - tl) / 0.5
              else 1.0 end
        p1 += d1; p2 += d2; q1 += e1; q2 += e2; r1 += g1; r2 += g2
        out[basis + m] =
          (Math.sin(p1) + Math.sin(p2) + Math.sin(q1) + Math.sin(q2) +
           Math.sin(r1) + Math.sin(r2)) * env
      end
    end
    peak = 0.0
    out.each { |v| a = v.abs; peak = a if a > peak }
    sk = 0.42 / peak
    out.map! { |v| v * sk }
    out
  end

  # Alle Sounds anlegen und bei der Engine anmelden.
  #
  # Einmal je Prozess: die Erzeugung ist deterministisch (kein Projektbezug)
  # und kostete vor der Optimierung über eine Sekunde, weil die 8-s-Musik
  # sampleweise in Ruby entstand. tools/sound_test.rb prüft, dass das
  # Ergebnis byte-gleich bleibt und zehnmaliges Registrieren nichts ändert.
  def register_all
    return true if @registered

    register_all!
    @registered = true
    true
  end

  # Nur für Werkzeuge/Tests: Merker verwerfen, damit neu gerechnet wird.
  def forget_registered!
    @registered = false
  end

  def register_all!
    # Schritt: kurzes, dumpfes Tritt-Rauschen
    schritt = mix(
      rauschen(0.09, vol: 0.30, decay: 0.07, glatt: 14, seed: 101),
      ton(95, 0.07, vol: 0.35, decay: 0.06),
    )
    Rune::Sound.register('schritt', RATE, to_bytes(schritt))

    # Klick (Menü): kurzer heller Blip
    klick = ton(1250, 0.05, vol: 0.45, decay: 0.04)
    Rune::Sound.register('klick', RATE, to_bytes(klick))

    # Jingle (Event): kleine Dur-Arpeggio C5-E5-G5-C6
    jingle = mix(
      versatz(ton(523.25, 0.16, vol: 0.40, decay: 0.14), 0.00),
      versatz(ton(659.25, 0.16, vol: 0.40, decay: 0.14), 0.11),
      versatz(ton(783.99, 0.16, vol: 0.40, decay: 0.14), 0.22),
      versatz(ton(1046.50, 0.30, vol: 0.42, decay: 0.28), 0.33),
    )
    Rune::Sound.register('jingle', RATE, to_bytes(jingle))

    # Ablehnen: zwei tiefe Buzzer
    ablehnen = mix(
      versatz(ton(196, 0.13, vol: 0.42, decay: 0.11), 0.00),
      versatz(ton(155, 0.20, vol: 0.42, decay: 0.18), 0.16),
    )
    Rune::Sound.register('ablehnen', RATE, to_bytes(ablehnen))

    # Sprung: aufsteigender Sweep
    sprung = ton(300, 0.16, vol: 0.40, decay: 0.15, slide: 320)
    Rune::Sound.register('sprung', RATE, to_bytes(sprung))

    # Landung: dumpfer Thud mit Rauschen
    landung = mix(
      ton(70, 0.13, vol: 0.55, decay: 0.11),
      rauschen(0.08, vol: 0.25, decay: 0.06, glatt: 20, seed: 202),
    )
    Rune::Sound.register('landung', RATE, to_bytes(landung))

    # Musik: Endlos-Loop, wird per Rune::Sound.loop gestartet.
    Rune::Sound.register('musik', MUSIK_RATE, to_bytes(musik))

    Rune::Log.info('7 Sounds registriert (schritt, klick, jingle, ablehnen, sprung, landung, musik)')
  end
end
