#encoding: utf-8
# ============================================================================
#  animations.rb - das F9-Register "Animationen" als Effektbeschreibung (B5).
#
#  Reine Datenlesart ohne Engine-Zustand: aus einem Datenbankeintrag werden
#  Farbe, Partikelzahl, Lebensdauer, Höhenversatz und Klang. battle.rb (XP 337)
#  und map_effects.rb (XP 207) spielen dieselbe Beschreibung ab, damit eine im
#  Editor gepflegte Animation überall gleich aussieht.
#
#  Feldvertrag mit F9 (`database_catalog.h`, Register 9):
#    frames    Einzelbilder  -> Partikelzahl (frames * 4, 4..64)
#    duration  Dauer Frames  -> Lebensdauer in Sekunden (Frames / 40)
#    position  top/middle/bottom/screen -> Höhenversatz bzw. Bildschirmmitte
#    color     RGB-Zahl      -> Partikelfarbe
#    se        Klangname     -> Rune::Sound (auch XP-Hash {name:, volume:})
#    sheet     Bild          -> C13: Texturname der Partikel (Textur-Partikel
#                               über Effects.burst texture:); ohne geladene
#                               Textur bleibt der Effekt farbig. Ohne eigene
#                               Farbe gilt Weiss, damit die Textur echt bleibt.
#
#  Altdaten im XP-Format bleiben gültig: `frame_max` zählt wie `frames`,
#  `animation_name` wie `sheet`, eine numerische `position` (0..3) wie
#  top/middle/bottom/screen.
#
#  Kopflos testbar: ruby -I game/engine tools/animations_test.rb
# ============================================================================

module Animations
  FRAME_RATE = 40.0                 # wie Graphics.frame_rate der Engine
  POSITIONEN = %w[top middle bottom screen].freeze
  VERSATZ = { 'top' => 0.6, 'middle' => 0.0, 'bottom' => -0.7, 'screen' => 1.2 }.freeze
  STANDARD_FARBE = 0xFFE14A
  STANDARD_BILDER = 4

  module_function

  def liste
    return [] unless defined?(::Database) && ::Database.respond_to?(:database)

    db = ::Database.database
    eintraege = db.is_a?(Hash) ? db['animations'] : nil
    eintraege.is_a?(Array) ? eintraege : []
  end

  # Eine Animation beim Namen, beim Schlüssel oder bei der Nummer. XP nennt
  # Animationen numerisch, Rune3D beim Namen - beides soll treffen.
  def defi(schluessel)
    key = schluessel.to_s.strip
    return nil if key.empty? || key == '0'

    sammlung = liste
    if /\A\d+\z/.match?(key)
      treffer = sammlung.find { |a| a.is_a?(Hash) && a['id'].to_s == key }
      return treffer if treffer
    end
    sammlung.find do |a|
      a.is_a?(Hash) && (a['name'].to_s.casecmp?(key) || a['key'].to_s.casecmp?(key))
    end
  end

  # Kampfposition der Animation: F9 schreibt top/middle/bottom/screen,
  # XP-Daten schreiben 0..3. Unbekanntes gilt als Mitte.
  def position(defi)
    wert = defi.is_a?(Hash) ? defi['position'] : nil
    wert = wert.to_s.strip.downcase
    return POSITIONEN[wert.to_i] || 'middle' if /\A\d+\z/.match?(wert)

    POSITIONEN.include?(wert) ? wert : 'middle'
  end

  # Klang als [Name, Lautstärke 0..1] oder nil. XP pflegt einen AudioFile-Hash,
  # F9 einen nackten Namen.
  def se(defi)
    return nil unless defi.is_a?(Hash)

    wert = defi['se']
    if wert.is_a?(Hash)
      name = wert['name'].to_s.strip
      return nil if name.empty?

      [name, (wert['volume'] || 80).to_i.clamp(0, 100) / 100.0]
    else
      name = wert.to_s.strip
      return nil if name.empty?

      [name, 0.7]
    end
  end

  # C13: Texturname der Animation. F9 pflegt `sheet`, XP-Altdaten nennen es
  # `animation_name`. Leer/fehlend ergibt nil: die Partikel bleiben dann
  # farbig statt texturiert. Der Name wird unverändert ans Backend gegeben -
  # ist die Textur nicht geladen, zeichnet Gfx.box automatisch farbig weiter.
  def sheet(defi)
    return nil unless defi.is_a?(Hash)

    name = (defi['sheet'] || defi['animation_name']).to_s.strip
    name.empty? ? nil : name
  end

  # Die reine Beschreibung - ohne Effects/Sound, damit sie prüfbar bleibt.
  def werte(defi)
    h = defi.is_a?(Hash) ? defi : {}
    pos = position(h)
    bilder = [(h['frames'] || h['frame_max'] || STANDARD_BILDER).to_i, 1].max
    dauer = (h['duration'] || bilder * 6).to_i
    dauer = bilder * 6 if dauer <= 0
    textur = sheet(h)
    # Mit Textur und ohne eigens gepflegte Farbe gilt Weiss, damit die Textur
    # unverfärbt erscheint; eine gepflegte Farbe tönt sie weiterhin.
    farbe = if h.key?('color') then h['color'].to_i
            elsif textur then 0xFFFFFF
            else STANDARD_FARBE end
    {
      'position' => pos,
      'color' => farbe,
      'count' => (bilder * 4).clamp(4, 64),
      'life' => (dauer / FRAME_RATE).clamp(0.1, 3.0),
      'speed' => pos == 'screen' ? 3.2 : 2.4,
      'size' => pos == 'screen' ? 0.22 : 0.14,
      'offset' => VERSATZ.fetch(pos, 0.0),
      'screen' => pos == 'screen',
      'sheet' => textur
    }
  end

  # Ausspielen an einem Weltpunkt. Ohne Effects bleibt der Klang; ohne Sound
  # bleibt der Effekt. Rückgabe ist die Beschreibung (für Protokolle/Tests).
  def spiele(x, y, z, defi)
    w = werte(defi)
    px = x
    py = y + w['offset']
    pz = z
    if w['screen'] && defined?(Rune::Player) && Rune::Player.respond_to?(:position)
      px, sy, pz = Rune::Player.position
      py = sy + w['offset']
    end
    if defined?(Effects) && Effects.respond_to?(:burst)
      Effects.burst(px, py, pz, color: w['color'], count: w['count'],
                    speed: w['speed'], size: w['size'], life: w['life'],
                    texture: w['sheet'])
    end
    klang = se(defi)
    if klang && defined?(Rune::Sound) && Rune::Sound.respond_to?(:play)
      Rune::Sound.play(klang[0], klang[1])
    end
    w
  end
end
