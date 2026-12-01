#encoding: utf-8
# ============================================================================
#  characters.rb - gemeinsame Auflösung von "Character" für XP-Befehle (A7).
#
#  XP nennt eine Spielfigur beim Typ und bei der Nummer: Spieler, dieses
#  Event oder ein Event der Karte. Rune3D kennt Spieler (Rune::Player),
#  Events (Game.events) und NPCs (Game.npcs). Diese Schicht übersetzt einmal
#  für alle Befehle, damit Bedingung (111), Operand (122) und Position (202)
#  dieselbe Figur meinen.
#
#  Werte einer Figur (XP Game_Character):
#    x / y            Kachelkoordinaten der Kartenebene (Welt-x / Welt-z)
#    screen_x/y       BildschirmPixel - die Kamera folgt dem Spieler, darum
#                     steht er in der Mitte; andere Figuren werden über den
#                     Kamerawinkel umgerechnet (3D-Näherung, 32 px je Meter)
#    direction        Blickrichtung 2/4/6/8
#    terrain_id       Rune3D hat keine Kachel-IDs; die Bodenhöhe zählt als
#                     Geländewert (dokumentierte 3D-Abweichung, A10)
#
#  Kopflos testbar: ruby -I game/engine tools/characters_test.rb
# ============================================================================

module Characters
  PIXEL_PRO_METER = 32.0
  SPIELER = %w[player spieler].freeze
  SELBST = %w[this_event event this selbst].freeze

  module_function

  # :spieler, ein Event/NPC-Objekt oder nil. Eine Zahl ist eine Event-ID
  # (XP: 0 = dieses Event), ein Name trifft Event oder NPC der Karte.
  def find(schluessel, owner = nil)
    key = schluessel.to_s.strip
    return :spieler if key.empty? || SPIELER.include?(key.downcase)
    return owner if SELBST.include?(key.downcase) && owner
    return owner if key == '0' && owner

    liste = []
    liste += Array(Game.events) if defined?(Game) && Game.respond_to?(:events)
    liste += Array(Game.npcs) if defined?(Game) && Game.respond_to?(:npcs)
    liste.find { |e| e.respond_to?(:name) && e.name.to_s.casecmp?(key) } ||
      liste.find { |e| e.respond_to?(:id) && e.id.to_s == key }
  end

  # XP-Adresse aus den Befehlsfeldern: `target` nennt die ART (player/
  # this_event/event), `event_id`/`character`/`src` die Figur selbst. Ohne
  # target gilt der Spieler, "event" ohne Angabe ist keine Adresse.
  def adresse(cmd, owner = nil)
    ziel = cmd['target'].to_s.strip.downcase
    kennung = cmd['character'] || cmd['event_id'] || cmd['src']
    leer = kennung.nil? || kennung.to_s.strip.empty?
    case ziel
    when 'player', 'spieler' then :spieler
    when 'this_event', 'self', 'selbst' then owner
    when 'event' then leer ? nil : find(kennung, owner)
    when '' then find(leer ? 'player' : kennung, owner)
    else find(leer ? ziel : kennung, owner)
    end
  end

  # Weltposition [x, y, z]; nil ohne Figur.
  def position(figur)
    return Rune::Player.position if figur == :spieler && defined?(Rune::Player)
    return figur.box_center if figur.respond_to?(:box_center)
    return [figur.x.to_f, hoehe(figur.x, figur.z), figur.z.to_f] if figur.respond_to?(:x)

    nil
  end

  def hoehe(x, z)
    defined?(Game) && Game.respond_to?(:gy) ? Game.gy(x.to_f, z.to_f).to_f : 0.0
  end

  def direction(figur)
    if figur == :spieler && defined?($game_player) && $game_player.respond_to?(:direction)
      return $game_player.direction.to_i
    end
    return figur.direction.to_i if figur.respond_to?(:direction)

    2
  end

  # Ein XP-Wert der Figur als Zahl (nil = unbekannter Parameter).
  def wert(figur, parameter)
    pos = position(figur)
    return nil unless pos

    x, y, z = pos
    case parameter.to_s.strip.downcase
    when 'x' then x.to_f
    when 'y', 'z' then z.to_f
    when 'height', 'hoehe' then y.to_f
    when 'screen_x', 'screen_y' then bildschirm(figur, parameter.to_s.downcase)
    when 'direction', 'richtung' then direction(figur).to_f
    when 'terrain_id', 'terrain' then y.to_f.round
    end
  end

  # BildschirmPixel. Die Kamera folgt dem Spieler: er steht in der Mitte.
  # Andere Figuren werden über den Kamerawinkel in die Bildschirmebene
  # gedreht (Näherung für 3D, 32 px je Meter wie XP-Kacheln).
  def bildschirm(figur, achse)
    pos = position(figur)
    return nil unless pos

    mitte_x = Graphics.width / 2.0
    mitte_y = Graphics.height / 2.0
    return (achse == 'screen_x' ? mitte_x : mitte_y).round if figur == :spieler

    bezug = defined?(Rune::Player) ? Rune::Player.position : [0.0, 0.0, 0.0]
    dx = pos[0].to_f - bezug[0].to_f
    dz = pos[2].to_f - bezug[2].to_f
    yaw = defined?(Rune::Camera) && Rune::Camera.respond_to?(:yaw) ? Rune::Camera.yaw.to_f : 0.0
    rechts = (dx * Math.cos(yaw)) - (dz * Math.sin(yaw))
    tiefe = (dx * Math.sin(yaw)) + (dz * Math.cos(yaw))
    achse == 'screen_x' ? (mitte_x + rechts * PIXEL_PRO_METER).round : (mitte_y - tiefe * PIXEL_PRO_METER).round
  end

  # XP 202: Figur versetzen. Richtung bleibt, wenn sie nicht genannt ist.
  def versetze(figur, x, z, richtung: nil)
    pos = position(figur)
    return false unless pos

    nx = x.nil? ? pos[0].to_f : x.to_f
    nz = z.nil? ? pos[2].to_f : z.to_f
    if figur == :spieler
      Rune::Player.teleport(nx, hoehe(nx, nz) + 0.2, nz)
      Game.reset_step_tracking if defined?(Game) && Game.respond_to?(:reset_step_tracking)
      if richtung && defined?($game_player) && $game_player.respond_to?(:direction=)
        $game_player.direction = richtung
      end
      return true
    end
    return false unless figur.respond_to?(:x) && figur.respond_to?(:z)

    figur.x = nx
    figur.z = nz
    if figur.respond_to?(:move_to)
      figur.move_to(nx, nz)
    elsif figur.respond_to?(:node) && figur.node.respond_to?(:position=)
      figur.node.position = [nx, hoehe(nx, nz), nz]
    end
    figur.direction = richtung if richtung && figur.respond_to?(:direction=)
    true
  end
end
