#encoding: utf-8
# ============================================================================
#  Ingame in 100 % RGSS - die Engine gehorcht den XP-Defaultscripts.
#
#  Ziel dieses Moduls: Der Spielablauf - Bewegung, Auslöser, Menü, Kampf,
#  Übergänge - kommt aus den editierbaren XP-Defaultscripts (F11). Die Engine
#  liefert nur noch das 3D-Backend (Terrain, Figuren, Kamera, Physik), die
#  RGSS-Primitive (Graphics/Input/Audio/Bitmap/Sprite/Window) und dünne
#  Adapter für das, was in 3D anders ist (Meter statt Kacheln).
#
#  Was hier konkret ersetzt wird (jeweils NUR wenn die XP-Quelle geladen ist,
#  sonst bleibt der Engine-Fallback unverändert):
#
#    Game_Player#update         -> Richtung aus Input.dir4 geht an die
#                                  Engine-Physik. Damit entscheidet RGSS,
#                                  wohin der Spieler läuft; die Engine rechnet
#                                  Meter/Sekunde. Kopflos unmöglich zu prüfen?
#                                  Nein: der Test setzt die Physik-Attrappe und
#                                  liest, was sie bekommt.
#    Game_Character#update_move -> analog statt kachelweise (bewusste
#                                  3D-Abweichung A10, siehe docs).
#    XP::Scene_Map#update       -> fährt die Kartenlogik (Interpreter,
#                                  Auslöser, NPCs) über Engine#update_map_step,
#                                  damit es genau EINEN Takt gibt. Szenenwechsel
#                                  und Übergänge bleiben XP-Code (071).
#
#  Sichtbar/messbar:
#    XP::Game.ingame_rgss?      Schalter (false = Engine-Steuerung behalten)
#    XP::Game.ingame_stats      Zähler des laufenden RGSS-Laufs
#    Rune::Player.script_moving? meldet der Engine "ein Script führt"
#
#  Kopflos testbar: ruby -I game/engine tools/rgss_ingame_test.rb
# ============================================================================

module XP
  module Game
    # EINE Quelle: @ingame_rgss. `ingame_rgss=` ist der Projekt-Schalter
    # (false = Engine-Steuerung behalten), `ingame_rgss?` liest ihn.
    @ingame_rgss = true
    @stats = { player: 0, moves: 0, steps: 0, map_steps: 0, synced: 0, tiles: 0 }

    class << self
      attr_accessor :ingame_rgss
    end

    def self.ingame_rgss? = instance_variable_get(:@ingame_rgss) != false

    # Namensraum-Falle: Projekt-Scripts laufen per XP.module_eval, dort
    # gewinnt XP::Game gegen ::Game. In XP heisst das Engine-Modul aber
    # schlicht Game (Game.scene, Game.map, Game.gy ...). Darum reicht XP::Game
    # alles Unbekannte an ::Game weiter, statt mit NoMethodError zu sterben.
    def self.method_missing(name, *args, &block)
      return ::Game.public_send(name, *args, &block) if defined?(::Game) && ::Game.respond_to?(name)

      super
    end

    def self.respond_to_missing?(name, include_private = false)
      (defined?(::Game) && ::Game.respond_to?(name)) || super
    end

    def self.ingame_stat(key, delta = 1)
      @stats[key] = (@stats[key] || 0) + delta
      nil
    end

    def self.ingame_stats = @stats.dup

    def self.ingame_reset!
      @stats = { player: 0, moves: 0, steps: 0, map_steps: 0, synced: 0, tiles: 0 }
    end
  end
end

# ============================================================================
#  Game_Character (XP 018-020): Bewegung als RGSS-Code, Ausführung in 3D.
#
#  XP schiebt `real_x`/`real_y` kachelweise und zeichnet das Sprite dazwischen.
#  Rune3D hat keine Kacheln: hier geht die RICHTUNG (und das Tempo aus
#  move_speed) an die Physik, die Figur selbst bleibt die Engine-Figur.
#  Richtungswechsel, Warten, Routen, Sprung - alles bleibt XP-Code.
# ============================================================================
module XPIngameCharacter
  # Von Game_Character#update gerufen (XP) - nur der Spieler wird gefahren.
  def update_move
    return super unless self.is_a?(::Game_Player) && XP::Game.ingame_rgss?

    XP::Game.ingame_stat(:player)
    if blockiert_fuer_bewegung?
      Rune::Player.hold_moving = true if Rune::Player.respond_to?(:hold_moving=)
      return
    end
    Rune::Player.hold_moving = false if Rune::Player.respond_to?(:hold_moving=)

    Rune::Player.speed = RgssFigure.tempo(@move_speed.to_i) if Rune::Player.respond_to?(:speed=)
    # Tempo kommt aus XP (move_speed 1..6), die Physik rechnet Meter/Sekunde;
    # RgssFigure.tempo ist die eine Umrechnung für beide Seiten.

    richtung = Input.dir4
    richtung = 0 if richtung.to_i.zero?
    unless richtung.zero?
      set_direction(richtung) if respond_to?(:set_direction)
      fwd, side = RgssFigure.eingabe_aus_richtung(richtung)
      rennen = Input.press?(Input::A)
      Rune::Player.move_input(fwd, side, rennen) if Rune::Player.respond_to?(:move_input)
      XP::Game.ingame_stat(:moves)
    end
    # Restanimation (Muster/Anime-Zähler) wie XP, aber ohne Kachel-Rechnung.
    update_walk_anime
  end

  # XP-Sperren, die auch für die Engine-Physik gelten. Eine Liste, dieselbe
  # Wahrheit wie Game_Player#update (022) und Scene_Map (071).
  def blockiert_fuer_bewegung?
    return true if $game_temp && $game_temp.message_window_showing
    return true if $game_system && $game_system.map_interpreter &&
                   $game_system.map_interpreter.running?

    @move_route_forcing == true
  end

  # Schritt-Zähler: XP zählt pro Kachel; 3D zählt die Engine pro Meter. Damit
  # Autorun/Bedingungen/Begegnungen trotzdem wie gewohnt laufen, meldet der
  # Spieler seinen Schritt hier weiter (Engine: increase_steps).
  def increase_steps
    XP::Game.ingame_stat(:steps)
    super if defined?(super)
  end

  private

  # Muster-Fortschritt wie XP update_move (nur die Anzeige, nicht die Position).
  def update_walk_anime
    @anime_count = (@anime_count || 0).to_f
    if @walk_anime
      @anime_count += 1.5
    elsif @step_anime
      @anime_count += 1.0
    end
    return unless @anime_count > 18 - @move_speed.to_i * 2

    if !@step_anime && (@stop_count || 0) > 0
      @pattern = @original_pattern || 0
    else
      @pattern = ((@pattern || 0) + 1) % 4
    end
    @anime_count = 0.0
  end
end

# ============================================================================
#  Game_Player (XP 022): der XP-Spieler und die Engine-Figur sind dieselbe
#  Figur.
#
#  Zwei Dinge müssen hier zusammenkommen, die XP getrennt hat:
#    * Die STEUERUNG ist XP (Input.dir4, Richtung, Tempo aus move_speed).
#    * Die POSITION kommt in 3D aus der Physik (Meter, Gravitation, Kollision).
#
#  Die Engine-Brücke (XPBoot.player_bridge!) hat `update` bereits ersetzt -
#  XP 022 läuft in der Karte also nicht mehr. Damit die Steuerung trotzdem
#  RGSS ist, ruft dieses Modul VOR dem Engine-Update `update_move` (dieselbe
#  Methode, die XP 022/019 ruft), und spiegelt danach die Physik-Position in
#  die XP-Koordinaten (@x/@y = Meter, real_* = *128 wie XP-Sprites).
#  Bewegung, Tempo und Sperren stehen damit im Script - die Engine rechnet.
# ============================================================================
module XPIngamePlayerSync
  # Eine gelaufene Kachel (1 m) - XP zählt Begegnungen pro Kachel. Ohne diese
  # Zählung fände in 100 % RGSS kein Zufallskampf statt (022 zählt nur beim
  # Kachel-Übergang, den es in 3D nicht gibt).
  KACHEL_METER = 1.0

  def update
    if XP::Game.ingame_rgss?
      update_move          # Steuerung + Tempo aus XP (siehe XPIngameCharacter)
      zaehle_kachel
    end
    super                  # Engine-Backend (Bewegungsstatus, Figuren)
    spiegle_position if XP::Game.ingame_rgss?
  end

  # XP-Koordinaten aus der Physik - NACH dem XP-Update, damit nichts
  # überschrieben wird, was der Script-Code gerade berechnet hat.
  def spiegle_position
    return unless defined?(Rune::Player) && Rune::Player.respond_to?(:position)

    px, py, pz = Rune::Player.position
    @x = px.to_f
    @y = pz.to_f
    @real_x = (@x * 128).to_i
    @real_y = (@y * 128).to_i
    XP::Game.ingame_stat(:synced)
  end

  # Begegnungs-Zähler wie XP 022 (eine Kachel = ein Zähler), nur aus der
  # gelaufenen Strecke. Teleports/Sprünge zählen nicht (Sprung > 3 m).
  def zaehle_kachel
    pos = Rune::Player.position
    @rgss_kachel_pos ||= [pos[0].to_f, pos[2].to_f]
    dx = pos[0].to_f - @rgss_kachel_pos[0]
    dz = pos[2].to_f - @rgss_kachel_pos[1]
    dist = Math.sqrt((dx * dx) + (dz * dz))
    return if dist < KACHEL_METER

    @rgss_kachel_pos = [pos[0].to_f, pos[2].to_f]
    return if dist > 3.0   # Sprung/Teleport: kein gelaufener Weg

    @encounter_count = @encounter_count.to_i - 1 if @encounter_count.to_i > 0
    XP::Game.ingame_stat(:tiles)
  end
end

# ============================================================================
#  Die XP-Karte fährt die Engine-Logik: XP::Scene_Map#update ruft pro Frame
#  Engine#update_map_step (Interpreter, Auslöser, NPCs, Begegnungen).
#
#  Warum: mit 100 % RGSS darf `$scene.main` (089) die einzige Taktquelle
#  sein. Liefe die Engine-Karte daneben, gäbe es zwei Interpreter, zwei
#  Auslöse-Prüfungen und doppelte Schritte. Darum: eine Karte, ein Update.
#
#  Was XP behält: Szenenwechsel (Kampf/Menü/Laden/Gameover), Grafiken,
#  Übergänge und das Message-Fenster aus 071 - nur die Logik kommt aus der
#  Engine, die die Daten aus den XP-Objekten liest.
# ============================================================================
module XPIngameMap
  # Die Brücke ersetzt `update` vollständig (nicht nur `call_pending_screens`),
  # darum merkt sie sich den XP-Code selbst - der Fallback
  # `XP::Game.ingame_rgss = false` muss weiterhin 071 erreichen können.
  # @xp_ingame_super muss Method-Objekt sein (Fiber-lokal, kein Klassenivar).
  def xp_ingame_super_update
    @xp_ingame_super ||= ::XP::Scene_Map.instance_method(:update).super_method
  end

  def update
    if XP::Game.ingame_rgss? && defined?(::Game) && ::Game.respond_to?(:update_map_step)
      # XP 071 ruft in dieser Reihenfolge: $game_map.update, Interpreter,
      # $game_player.update, $game_system, $game_screen. Den Karten-Teil
      # (Interpreter, Auslöser, NPCs) fährt die Engine; den SPIELER muss der
      # XP-Code selbst fahren - ohne diesen Aufruf käme Input.dir4 nie an die
      # Physik und es gäbe weder Bewegung noch Schritte.
      $game_player.update if $game_player.respond_to?(:update)
      ::Game.update_map_step
      XP::Game.ingame_stat(:map_steps)
      # Danach die Bildschirm-Weiche aus 071 - dieselbe Reihenfolge wie dort:
      # Begegnung vormerken, dann Kampf/Menü/Laden/Namenseingabe/Debug setzen.
      # Beides nur, wenn der Spieler steht (071: "unless $game_player.moving?").
      unless $game_player.respond_to?(:moving?) && $game_player.moving?
        call_pending_encounter
        call_pending_screens
      end
      return
    end
    xp_ingame_super_update&.bind(self)&.call
  end

  # XP 071, Block "If encounter list isn't empty, and encounter count is 0":
  # GENAU die XP-Regel (Liste nicht leer, Interpreter frei, nicht gesperrt,
  # Truppe vorhanden), nur als Methode, weil die Brücke `update` ersetzt und
  # der Block sonst nie liefe. Den Zähler führt XP selbst: Game_Player#update
  # (022) zieht encounter_count am Ende jeder Bewegung um 1 ab. Den Kampf
  # startet danach call_battle über call_pending_screens.
  def call_pending_encounter
    return unless $game_player && $game_map && $game_temp && $game_system
    return unless $game_player.respond_to?(:encounter_count)
    return unless $game_player.encounter_count.to_i.zero?

    liste = $game_map.respond_to?(:encounter_list) ? $game_map.encounter_list : []
    return if liste.empty?
    return if $game_system.respond_to?(:map_interpreter) &&
              $game_system.map_interpreter.respond_to?(:running?) &&
              $game_system.map_interpreter.running?
    return if $game_system.respond_to?(:encounter_disabled) && $game_system.encounter_disabled
    return unless $game_temp.respond_to?(:battle_calling) && $game_temp.respond_to?(:battle_troop_id)

    truppe = liste[rand(liste.size)]
    # XP prüft $data_troops[troop_id]; die Engine kennt Truppen unter Namen.
    return if defined?($data_troops) && $data_troops && !$data_troops[truppe]

    $game_temp.battle_calling = true
    $game_temp.battle_troop_id = truppe
    $game_temp.battle_can_escape = true
    $game_temp.battle_can_lose = false
    $game_temp.battle_proc = nil
  rescue StandardError => e
    Rune::Log.warn("Begegnung (RGSS 071): #{e.class}: #{e.message}")
  end

  # XP Scene_Map#update, Abschnitt "If player is not moving" - dieselben
  # Methoden (call_battle/call_shop/...) aus 071. Bewusst hier statt in der
  # Engine, damit die Szenenwechsel RGSS bleiben.
  def call_pending_screens
    temp = $game_temp
    return unless temp

    # Jedes Flag einzeln prüfen: ein fremdes Game_Temp (Projekt-Code, alte
    # Stände) darf die Karte nicht mit NoMethodError anhalten.
    if temp.respond_to?(:battle_calling) && temp.battle_calling
      call_battle
    elsif temp.respond_to?(:shop_calling) && temp.shop_calling
      call_shop
    elsif temp.respond_to?(:name_calling) && temp.name_calling
      call_name
    elsif temp.respond_to?(:menu_calling) && temp.menu_calling
      call_menu
    elsif temp.respond_to?(:save_calling) && temp.save_calling
      call_save
    elsif temp.respond_to?(:debug_calling) && temp.debug_calling
      call_debug
    end
  end
end

# ============================================================================
#  Installation: nach den Defaults, VOR den Projekt-Scripts. Projekt-Code, der
#  dieselben Methoden überschreibt, gewinnt danach wie in XP.
# ============================================================================
module XPIngameBridge
  module_function

  def install!
    return false unless defined?(::Game_Character)

    ::Game_Character.prepend(XPIngameCharacter) unless ::Game_Character.ancestors.include?(XPIngameCharacter)
    ::Game_Player.prepend(XPIngamePlayerSync) if defined?(::Game_Player) &&
                                                !::Game_Player.ancestors.include?(XPIngamePlayerSync)
    if defined?(::XP::Scene_Map) && !::XP::Scene_Map.ancestors.include?(XPIngameMap)
      ::XP::Scene_Map.prepend(XPIngameMap)
    end
    true
  end
end
