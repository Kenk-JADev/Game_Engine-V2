#encoding: utf-8
# ============================================================================
#  Bildschirm-Effekte (Etappe 20f, RPG Maker XP 223 "Tone", 224 "Flash" und
#  225 "Shake").
#
#  XP führt beides in $game_screen (Game_Screen#start_tone_change /
#  start_flash) und zeichnet es in Scene_Map über der Welt. Rune3D hat keinen
#  Post-Processing-Pass; die Effekte laufen deshalb als Vollbild-Overlays in der
#  UI-Schicht (Rune::Gfx.rect) - wie UI.abdunkeln, nur mit Verlauf:
#
#    ScreenFx.tone(r: -34, g: 0, b: 68, gray: 0, frames: 60)
#    ScreenFx.flash('weiss', strength: 255, frames: 20)
#    ScreenFx.shake(power: 5, speed: 5, frames: 40)
#    ScreenFx.update(dt)   # im Engine-Takt, XP-Frames zu 40/s
#    ScreenFx.draw         # einmal pro Frame, über Welt und UI
#
#  Dauer in XP-Frames (Graphics.frame_rate, 40/s). `frames: 0` schaltet sofort.
#
#  Bewusst genähert (Doku: architecture.md, LOGIK AD.13):
#    - Positive Farbanteile (r/g/b > 0) legen einen Farb-Schleier auf, negative
#      einen dunklen Schleier im Gegenanteil; XP verschiebt dagegen die
#      Farbkanäle selbst (echtes Ton-Mapping bräuchte einen Shader).
#    - gray > 0 legt einen grauen Schleier darüber; echtes Entsättigen kann die
#      Rect-Schicht nicht.
#    - Wackeln verschiebt die Kamera (Rune::Camera.shake) sinusförmig mit
#      abnehmender Stärke; XP ruckelt dagegen in zufälligen Sprüngen. Stärke
#      und Speed bestimmen die Amplitude, die Dauer den Abbau.
#  Der Verlauf (Ein-/Ausblenden über frames) ist dagegen XP-gleich.
# ============================================================================

module ScreenFx
  FARBEN = {
    'weiss' => 0xFFFFFF, 'rot' => 0xFF4A4A, 'gruen' => 0x4AFF6B,
    'blau' => 0x4A8CFF, 'gelb' => 0xFFE14A
  }.freeze
  STANDARD_FARBE = 'weiss'
  MAX_TONE = 255      # XP: -255..255 je Kanal
  MAX_STAERKE = 255   # XP: Flash-Stärke 0..255
  MIN_SHAKE = 1       # XP: Stärke/Geschwindigkeit 1..9
  MAX_SHAKE = 9

  @tone = nil          # { r:, g:, b:, gray: } aktuell
  @tone_von = nil      # Ausgangswert des laufenden Übergangs
  @tone_ziel = nil
  @tone_rest = 0.0     # Sekunden
  @tone_dauer = 0.0
  @flash = nil         # { farbe:, strength:, dauer:, rest: }
  @shake = nil         # { power:, speed:, dauer:, rest:, phase:, x:, y: }

  class << self
    # Leser mit eigenem Namen: `tone`/`flash` sind die Setter (XP-Stil).
    def tone_aktuell = @tone
    def flash_aktuell = @flash
    def shake_aktuell = @shake

    def frame_rate
      defined?(Graphics) && Graphics.respond_to?(:frame_rate) ? Graphics.frame_rate.to_f : 40.0
    end

    # Bildschirmton setzen bzw. über `frames` dorthin überblenden.
    # Rückgabe false, wenn ein Wert außerhalb -255..255 liegt (dann passiert
    # nichts; MapCheck meldet solche Werte schon in den Daten).
    def tone(r: nil, g: nil, b: nil, gray: nil, frames: 0)
      ziel = { r: r.to_i, g: g.to_i, b: b.to_i, gray: gray.to_i }
      return false unless ziel.values.all? { |v| v.between?(-MAX_TONE, MAX_TONE) }

      dauer = dauer_sekunden(frames)
      if dauer.zero?
        @tone = ziel
        @tone_von = nil
        @tone_ziel = nil
        @tone_rest = 0.0
        @tone_dauer = 0.0
      else
        @tone_von = @tone || { r: 0, g: 0, b: 0, gray: 0 }
        @tone_ziel = ziel
        @tone_dauer = dauer
        @tone_rest = dauer
        @tone = @tone_von.dup
      end
      Rune::Log.info("ScreenFx: Ton r=#{ziel[:r]} g=#{ziel[:g]} b=#{ziel[:b]} " \
                     "gray=#{ziel[:gray]} (#{frames} Frames)")
      true
    end

    # Blitz: Farbe (weiss/rot/gruen/blau/gelb), Stärke 0..255, Dauer.
    # A2 (RGSS $game_screen.start_flash): zusätzlich echte RGB-Werte - ein
    # Integer 0xRRGGBB, ein Hex-String ('FF8800'/'#ff8800'), ein RPG::Color
    # oder [r, g, b]. Damit blitzt ein Script in genau seiner Farbe statt in
    # der nächstliegenden der fünf Namen.
    def flash(farbe = STANDARD_FARBE, strength: MAX_STAERKE, frames: 20)
      hex = rgb_wert(farbe)
      name = farbe.is_a?(String) || farbe.is_a?(Symbol) ? farbe.to_s.strip.downcase : ''
      if hex.nil?
        name = STANDARD_FARBE if name.empty?
        return false unless FARBEN.key?(name)

        hex = FARBEN[name]
      else
        name = FARBEN.key(hex) || 'rgb'
      end
      staerke = strength.to_i.clamp(0, MAX_STAERKE)
      dauer = dauer_sekunden(frames)
      # Dauer 0 = ein einzelner Frame in voller Stärke (XP zeigt ihn trotzdem).
      dauer = 1.0 / frame_rate if dauer.zero?
      @flash = { farbe: name, hex: hex, strength: staerke, dauer: dauer, rest: dauer }
      Rune::Log.info("ScreenFx: Blitz #{name} #{staerke} (#{frames} Frames)")
      true
    end

    # A2: RGB aus Zahl/Hex-String/Color/Array. nil = kein RGB-Wert (Name).
    def rgb_wert(farbe)
      werte = if farbe.is_a?(Integer)
                return farbe.clamp(0, 0xFFFFFF)
              elsif farbe.is_a?(Array)
                farbe
              elsif farbe.respond_to?(:red) && farbe.respond_to?(:blue)
                [farbe.red, farbe.green, farbe.blue]
              elsif farbe.is_a?(String)
                text = farbe.strip.delete_prefix('#')
                return nil unless text.match?(/\A\h{6}\z/)

                return text.to_i(16)
              end
      return nil unless werte.is_a?(Array) && werte.size >= 3

      r, g, b = werte.first(3).map { |v| v.to_i.clamp(0, 255) }
      (r << 16) | (g << 8) | b
    end

    # Bildschirmwackeln (XP 225): power/speed 1..9, Dauer in Frames.
    # C11: zusätzliches Rotations-Wackeln (Pitch/Yaw/Roll). `rotation` 0..1
    # bestimmt den Anteil (0 = nur positional, Standard 0.5). Rückgabe false,
    # wenn ein Wert außerhalb 1..9 bzw. frames negativ ist.
    def shake(power: 5, speed: 5, frames: 40, rotation: 0.5)
      staerke = power.to_i
      tempo = speed.to_i
      return false unless staerke.between?(MIN_SHAKE, MAX_SHAKE) &&
                          tempo.between?(MIN_SHAKE, MAX_SHAKE) && frames.to_i >= 0

      rot = rotation.to_f.clamp(0.0, 1.0)
      dauer = dauer_sekunden(frames)
      dauer = 1.0 / frame_rate if dauer.zero?
      @shake = { power: staerke, speed: tempo, dauer: dauer, rest: dauer,
                 phase: 0.0, x: 0.0, y: 0.0, rotation: rot,
                 pitch: 0.0, yaw: 0.0, roll: 0.0 }
      Rune::Log.info("ScreenFx: Wackeln power=#{staerke} speed=#{tempo} rotation=#{rot} (#{frames} Frames)")
      true
    end

    def update(dt)
      if @tone_ziel && @tone_rest.positive?
        @tone_rest = [@tone_rest - dt, 0.0].max
        anteil = @tone_dauer.positive? ? (1.0 - @tone_rest / @tone_dauer) : 1.0
        @tone = @tone_von.each_with_object({}) do |(kanal, von), hash|
          hash[kanal] = (von + (@tone_ziel[kanal] - von) * anteil).round
        end
        if @tone_rest.zero?
          @tone = @tone_ziel.dup
          @tone_von = nil
          @tone_ziel = nil
          @tone_dauer = 0.0
        end
      end
      @flash[:rest] -= dt if @flash
      @flash = nil if @flash && @flash[:rest] <= 0.0

      if @shake
        @shake[:rest] = [@shake[:rest] - dt, 0.0].max
        if @shake[:rest].zero?
          @shake = nil
          setze_kamera_wackeln(0.0, 0.0)
        else
          # Amplitude aus Stärke und Tempo (XP rechnet ähnlich in Pixeln),
          # Abbau linear über die Restzeit, sinusförmiger Verlauf.
          restanteil = @shake[:rest] / @shake[:dauer]
          amplitude = @shake[:power] * (@shake[:speed] + 1) / 1000.0 * restanteil
          @shake[:phase] += (@shake[:speed] + 1) * 0.9 * (dt * frame_rate)
          @shake[:x] = amplitude * Math.sin(@shake[:phase])
          @shake[:y] = amplitude * Math.cos(@shake[:phase]) * 0.5
          # C11: Rotations-Anteil in Radiant, gegenphasig je Achse, damit das
          # Bild taumelt statt nur zu zittern. Max ~3 Grad bei Stärke 9.
          rot_amp = amplitude * (@shake[:rotation] || 0.0) * 5.0
          ph = @shake[:phase]
          @shake[:pitch] = rot_amp * Math.sin(ph * 1.3)
          @shake[:yaw] = rot_amp * Math.cos(ph * 0.9)
          @shake[:roll] = rot_amp * Math.sin(ph * 0.7) * 0.5
          setze_kamera_wackeln(@shake[:x], @shake[:y],
                               @shake[:pitch], @shake[:yaw], @shake[:roll])
        end
      end
    end

    # Alles zurücksetzen (neues Spiel, F5) - XP: $game_screen = Game_Screen.new.
    def reset
      @tone = nil
      @tone_von = nil
      @tone_ziel = nil
      @tone_rest = 0.0
      @tone_dauer = 0.0
      @flash = nil
      @shake = nil
      setze_kamera_wackeln(0.0, 0.0)
    end

    def aktiv?
      !@tone.nil? || !@flash.nil? || !@shake.nil?
    end

    # Aktuelle Deckkraft des Blitzes (0..1) - für Tests und Skripte.
    def flash_alpha
      return 0.0 if @flash.nil? || @flash[:dauer] <= 0.0

      (@flash[:strength] / MAX_STAERKE.to_f) * (@flash[:rest] / @flash[:dauer])
    end

    # Einmal pro Frame zeichnen (nach Welt und UI, vor der Bildschirmblende).
    def draw
      return unless aktiv?

      w = Rune::Window.width
      h = Rune::Window.height
      if @tone
        zeichne_tone(w, h)
      end
      if @flash
        Rune::Gfx.rect(0, 0, w, h, @flash[:hex] || FARBEN[@flash[:farbe]], flash_alpha)
      end
    end

    private

    def zeichne_tone(w, h)
      r = @tone[:r].clamp(-MAX_TONE, MAX_TONE)
      g = @tone[:g].clamp(-MAX_TONE, MAX_TONE)
      b = @tone[:b].clamp(-MAX_TONE, MAX_TONE)
      gray = @tone[:gray].clamp(-MAX_TONE, MAX_TONE)
      # Positive Anteile: Farb-Schleier in der Mischfarbe.
      pos = [r, g, b].map { |v| v.positive? ? v : 0 }
      staerkster = pos.max.to_i
      if staerkster.positive?
        farbe = (pos[0] << 16) | (pos[1] << 8) | pos[2]
        Rune::Gfx.rect(0, 0, w, h, farbe, staerkster / MAX_TONE.to_f * 0.55)
      end
      # Negative Anteile: dunkler Schleier im Gegenanteil (Annäherung an XP).
      neg = [r, g, b].map { |v| v.negative? ? -v : 0 }
      dunkel = neg.max.to_i
      if dunkel.positive?
        gegen = ((255 - neg[0]) << 16) | ((255 - neg[1]) << 8) | (255 - neg[2])
        Rune::Gfx.rect(0, 0, w, h, gegen, dunkel / MAX_TONE.to_f * 0.45)
      end
      # Grau: Schleier (echtes Entsättigen kann die Rect-Schicht nicht).
      if gray.positive?
        Rune::Gfx.rect(0, 0, w, h, 0x808080, gray / MAX_TONE.to_f * 0.40)
      end
    end

    # Kamera-Versatz setzen, wenn die Engine ihn anbietet (kopflose Tests
    # ersetzen Rune::Camera durch eine Attrappe). C11: zusätzlich Rotation.
    def setze_kamera_wackeln(x, y, pitch = 0.0, yaw = 0.0, roll = 0.0)
      if defined?(Rune::Camera) && Rune::Camera.respond_to?(:shake=)
        Rune::Camera.shake = [x, y]
      end
      return unless defined?(Rune::Camera) && Rune::Camera.respond_to?(:shake_rotation=)

      Rune::Camera.shake_rotation = [pitch, yaw, roll]
    end

    def dauer_sekunden(frames)
      [frames.to_i, 0].max / frame_rate
    end
  end
end
