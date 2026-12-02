#encoding: utf-8
# ============================================================================
#  B8: Playtest-Optionen — die Engine-Seite.
#
#  Der Editor (F4) kann jetzt mehr als "aktuelle Karte direkt starten":
#  Startposition/Blickrichtung, Titelbild zeigen, Debug-Modus und ein
#  Kampf-Test mit einer Truppe. Übertragen werden die Angaben als eigene
#  Umgebungsvariablen (wie RUNE_PLAYTEST_MAP), damit Unicode und Leerzeichen
#  exakt ankommen:
#
#    RUNE_PLAYTEST_START_X / _START_Z   Startposition in Metern (beide nötig)
#    RUNE_PLAYTEST_YAW                  Blickrichtung in Grad
#    RUNE_PLAYTEST_TITLE                "1" = über das Titelbild starten
#    RUNE_PLAYTEST_DEBUG                "1" = Debug-Modus ($DEBUG für Skripte)
#    RUNE_PLAYTEST_BATTLE               Truppen-ID oder Name für den Kampf-Test
#
#  Die Vorgaben werden EINMAL gelesen und gelöscht: ein F5-Neustart soll die
#  Karte neu aufbauen, aber nicht eine alte Startposition oder einen alten
#  Kampf erneut erzwingen. Ohne Variablen bleibt alles wie bisher.
#
#  Eigener Code bleibt geschützt: das Modul setzt nur $DEBUG und liefert
#  Daten. Es überschreibt keine Szene und keinen Befehl; eigene Skripte können
#  Playtest.debug? jederzeit selbst abfragen.
#
#     ruby -I game/engine tools/playtest_test.rb
# ============================================================================

module Playtest
  # Dieselbe Obergrenze wie im Editor (editor/playtest_options.h).
  MAX_KOORDINATE = 1_000_000.0

  OPTIONEN = %w[
    RUNE_PLAYTEST_START_X RUNE_PLAYTEST_START_Z RUNE_PLAYTEST_YAW
    RUNE_PLAYTEST_TITLE RUNE_PLAYTEST_DEBUG RUNE_PLAYTEST_BATTLE
  ].freeze

  class << self
    # Vorgaben einmalig aus der Umgebung lesen und löschen. Unbrauchbare
    # Angaben werden verworfen (mit Warnung), nie still durch eine andere
    # ersetzt - sonst starte der Playtest an einem anderen Ort als gewählt.
    def read_environment!
      roh = {}
      OPTIONEN.each { |name| roh[name] = ENV.delete(name) }
      @position = nil
      @yaw = nil
      @title = flag?(roh['RUNE_PLAYTEST_TITLE'])
      @debug = flag?(roh['RUNE_PLAYTEST_DEBUG'])
      @battle = text(roh['RUNE_PLAYTEST_BATTLE'])

      x = zahl(roh['RUNE_PLAYTEST_START_X'])
      z = zahl(roh['RUNE_PLAYTEST_START_Z'])
      if !x.nil? && !z.nil? && koordinate?(x) && koordinate?(z)
        @position = { 'x' => x, 'z' => z }
      elsif !roh['RUNE_PLAYTEST_START_X'].nil? || !roh['RUNE_PLAYTEST_START_Z'].nil?
        warn_once('Startposition braucht zwei endliche Zahlen innerhalb von ' \
                  "±#{MAX_KOORDINATE.to_i}; Kartenstart bleibt")
      end

      winkel = zahl(roh['RUNE_PLAYTEST_YAW'])
      if winkel
        @yaw = winkel % 360.0
      elsif !roh['RUNE_PLAYTEST_YAW'].nil?
        warn_once('Blickrichtung ist keine endliche Zahl; Kartenstart bleibt')
      end

      # Ein Kampf braucht ein laufendes Spiel. Die Mischung ist schon in der
      # CLI ungültig; hier zusätzlich absichern (direkt gesetzte Umgebung).
      if @battle && @title
        warn_once('Kampf-Test und Titelbild schließen sich aus; Titelbild verworfen')
        @title = false
      end
      self
    end

    # Startposition als Hash für enter_map(start_override:) - nil bedeutet
    # "Kartenstart bzw. Projektstart verwenden" (bisheriges Verhalten).
    def position
      @position
    end

    def yaw
      @yaw
    end

    def title?
      @title == true
    end

    def debug?
      @debug == true
    end

    def battle_troop
      @battle
    end

    def battle?
      !@battle.nil?
    end

    # Ist überhaupt eine Option gesetzt? Der Kurztext im Editor nutzt dasselbe
    # Kriterium; hier dient es Tests und der Diagnose.
    def options?
      !@position.nil? || !@yaw.nil? || title? || debug? || battle?
    end

    # Startvorgabe mit der Playtest-Position zusammenführen. Die Position aus
    # F4 hat Vorrang vor dem Projektstart; Blickrichtung wird ergänzt, wenn
    # angegeben. Ohne Playtest-Position bleibt die übergebene Vorgabe exakt
    # erhalten (auch nil), damit der normale Start unverändert bleibt.
    def start_override(project_start)
      return project_start if @position.nil?

      basis = project_start.is_a?(Hash) ? project_start.dup : {}
      basis['x'] = @position['x']
      basis['z'] = @position['z']
      basis['yaw'] = @yaw unless @yaw.nil?
      basis
    end

    # $DEBUG für eigene Skripte setzen. Bewusst nur dieses eine Global -
    # die Engine verändert sonst nichts an der Skriptumgebung.
    def apply_debug!
      $DEBUG = true if debug?
      debug?
    end

    # Kampf-Test nach dem Kartenaufbau starten. Gibt true zurück, wenn ein
    # Kampf angefordert und gestartet wurde. Eine unbekannte Truppe meldet
    # Battle.start selbst und der Playtest läuft normal weiter.
    #
    # Wichtig: derselbe Weg wie ein Zufallskampf oder ein Event-Befehl.
    # Game.battle_start übernimmt zusätzlich die Kampfszene für eine XP-Karte
    # (S8: die Kartenschleife endet beim Szenenwechsel). Nur ohne Game wird
    # Battle.start direkt gerufen - das ist der kopflose Testpfad.
    def start_battle!
      return false unless battle?

      if defined?(Game) && Game.respond_to?(:battle_start)
        Game.battle_start(@battle, can_escape: true, can_lose: false)
        return true
      end
      return false unless defined?(Battle) && Battle.respond_to?(:start)

      Battle.start(@battle, can_escape: true, can_lose: false)
      true
    end

    # Für Tests und einen bewussten Neustart ohne Vorgaben.
    def reset!
      @position = nil
      @yaw = nil
      @title = false
      @debug = false
      @battle = nil
      self
    end

    private

    def flag?(wert)
      wert.to_s.strip == '1'
    end

    # Die Kommandozeile schreibt UTF-8. Auf Windows liefert ENV das bereits
    # so; andere Laufzeiten (ruby.wasm) geben ASCII-8BIT. Deshalb wird die
    # Kodierung hier ausdrücklich gesetzt und geprüft - ein Truppenname mit
    # kaputten Bytes wird verworfen statt falsch weitergereicht.
    def utf8(wert)
      return nil if wert.nil?

      text = wert.to_s.dup.force_encoding(Encoding::UTF_8)
      text.valid_encoding? ? text : nil
    end

    def text(wert)
      sauber = utf8(wert)
      return nil if sauber.nil?

      sauber = sauber.strip
      sauber.empty? ? nil : sauber
    end

    # Eine Zahl aus der Umgebung. Leerzeichen sind erlaubt, Komma nicht:
    # die Kommandozeile schreibt immer einen Punkt.
    def zahl(wert)
      sauber = utf8(wert)
      return nil if sauber.nil?

      sauber = sauber.strip
      return nil if sauber.empty?
      return nil unless /\A-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?\z/.match?(sauber)

      zahl = Float(sauber)
      zahl.finite? ? zahl : nil
    rescue ArgumentError, FloatDomainError
      nil
    end

    def koordinate?(wert)
      wert.finite? && wert.abs <= MAX_KOORDINATE
    end

    def warn_once(meldung)
      return unless defined?(Rune::Log) && Rune::Log.respond_to?(:warn)

      Rune::Log.warn("Playtest: #{meldung}")
    rescue StandardError
      nil
    end
  end

  reset!
end
