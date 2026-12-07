#encoding: utf-8
# ============================================================================
#  Ingame in 100 % RGSS - Schritt 1: Game_Character faehrt, die Engine gehorcht.
#
#  Bisher hat die C++-Engine WASD gelesen und den Spieler bewegt; die
#  XP-Defaultscripts (Game_Player#update, Input.dir4, Game_Character#move_*) 
#  liefen parallel dazu und durften nichts anfassen. Das ist jetzt umgedreht:
#
#    Game_Character (XP 018-020) berechnet die Bewegung als echter RGSS-Code
#    (move_down/up/left/right, passable?, real_x/real_y, move_speed),
#    und die Engine uebernimmt nur noch das Ergebnis:
#
#    Rune::Player.move_input(fwd, side, run)   Wunschrichtung fuer die Physik
#    Rune::Player.hold_moving = true/false      Dialog/Menue friert die Figur
#    Rune::Player.speed = meter/sekunde         Geh-/Renn-Tempo aus move_speed
#    Rune::Player.radius= / .height=            Koerpergroesse (Kollision)
#    Rune::Player.wish_direction               Richtung, die die Physik nimmt
#
#  Wichtig (bewusste 3D-Abweichung, A10): Die Bewegung bleibt ANALOG. XP
#  schiebt die Figur kachelweise (MoveRoute/32-Pixel-Schritte); in 3D gibt es
#  keine Kacheln, deshalb setzt Game_Character#update_movement nur die
#  Richtung und die Engine rechnet Meter pro Sekunde. Alle XP-Aufrufer
#  (Event-Befehle "Spieler bewegen", Autorun/Dialog-Sperren, Routen) bleiben
#  unveraendert, weil sie dieselben Methoden rufen.
#
#  `Rune::Player.script_moving?` meldet, ob ein Script fuehrt (C++-Wahrheit);
#  in reinen Ruby-Tests fehlt die Bindung - dann gilt schlicht "nein".
#
#  Kopflos testbar: ruby -I game/engine tools/rgss_ingame_test.rb
# ============================================================================

# ============================================================================
#  RGSS-Figur: eine gemeinsam genutzte Berechnung fuer Spieler, Events und
#  NPCs. Was die Engine als "Figur" zeichnet, bekommt hier seine Bewegung.
# ============================================================================
module RgssFigure
  # XP: 128 Einheiten pro Kachel; eine Rune3D-Kachel ist 1 Meter.
  KACHEL = 1.0
  # XP move_speed 1..6 -> Meter/Sekunde (XP: 1 = 1/8, 6 = doppelt so schnell
  # wie 4). 4 entspricht dem bisherigen Gehtempo (3.4 m/s).
  GESCHWINDIGKEIT = { 1 => 0.9, 2 => 1.6, 3 => 2.5, 4 => 3.4, 5 => 4.6, 6 => 6.2 }.freeze
  RENN_FAKTOR = 1.9   # Shift wie in der Engine (run_multiplier)
  FRAME = 1.0 / 40.0  # XP-Framerate; nur fuer Schwellen, die Engine tickt dt

  module_function

  def tempo(move_speed, rennen: false)
    basis = GESCHWINDIGKEIT[move_speed.to_i] || GESCHWINDIGKEIT[4]
    rennen ? basis * RENN_FAKTOR : basis
  end

  # Richtung (2/4/6/8) aus einer Bewegung in Kartenrichtung. y waechst wie in
  # XP nach unten, in der Welt ist das +z.
  def richtung_aus(dx, dz)
    return 6 if dx > 0
    return 4 if dx < 0
    return 2 if dz > 0
    return 8 if dz < 0

    0
  end

  # RGSS-Richtung -> Wunschrichtung fuer die Physik (vorwaerts, seitwaerts).
  # Die Physik rechnet relativ zur Kamera; hier wird die SICHTACHSE benutzt,
  # damit "oben" auch nach vorne laeuft (bewusste 3D-Abweichung).
  def eingabe_aus_richtung(richtung)
    case richtung.to_i
    when 8 then [1.0, 0.0]
    when 2 then [-1.0, 0.0]
    when 6 then [0.0, 1.0]
    when 4 then [0.0, -1.0]
    else [0.0, 0.0]
    end
  end

  # Aktuelle Wunschrichtung der Engine (Einheitsvektor in Welt-XZ) als
  # RGSS-Richtung. Die Engine kennt die Kameradrehung; das Script nicht.
  def engine_richtung
    return 0 unless defined?(Rune::Player) && Rune::Player.respond_to?(:wish_direction)

    wx, wz = Rune::Player.wish_direction
    return 0 if wx.to_f.abs < 1e-4 && wz.to_f.abs < 1e-4

    # Kamera-Yaw: die Physik rechnet wish = (sin*fwd+cos*side, cos*fwd-sin*side).
    # Fuer die Rueckrichtung genuegt die Vorzeichenlage der Kamerablickrichtung.
    yaw = defined?(Rune::Camera) && Rune::Camera.respond_to?(:yaw) ? Rune::Camera.yaw.to_f : Math::PI
    fx = Math.sin(yaw)
    fz = Math.cos(yaw)
    vorwaerts = wx * fx + wz * fz
    seitwaerts = wx * Math.cos(yaw) - wz * Math.sin(yaw)
    if vorwaerts.abs >= seitwaerts.abs
      vorwaerts >= 0 ? 8 : 2
    else
      seitwaerts >= 0 ? 6 : 4
    end
  end

  # Koerpergroesse einer Figur: XP-Figuren sind 32 px breit/48 px hoch; in
  # Metern ist das 0,25 m Radius und 1,75 m Hoehe (Spieler wie Engine-Standard).
  def koerper(scale_hoehe = 1.8)
    radius = 0.25
    [radius, scale_hoehe]
  end
end
