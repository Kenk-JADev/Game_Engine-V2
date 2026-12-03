#encoding: utf-8
# ============================================================================
#  Scene_End (A5, XP 088) - Abspann/Ende-Dialog.
#
#  XP endet nach dem Abspann mit denselben drei Wegen wie der Titel:
#  Neues Spiel, Fortsetzen (Spielstand laden) oder Beenden. Der Event-Befehl
#  `game_end`/`ending` setzt $scene hierher; Projekt-Skripte dürfen die Szene
#  überschreiben, um einen eigenen Abspann zu zeigen.
# ============================================================================

class Scene_End < Scene_Selectable
  BEFEHLE = ['Neues Spiel', 'Fortsetzen', 'Beenden'].freeze

  attr_reader :text

  def initialize(text: nil, rueckkehr: nil)
    super(rueckkehr: rueckkehr)
    @text = text.to_s
    @index = 0
    @start = Time.now.to_f
  end

  def titel = 'Ende'

  def liste
    BEFEHLE
  end

  def listen_texte
    BEFEHLE.dup
  end

  # Wie Scene_Gameover: kurz keine Eingaben, damit die letzte Kampf- oder
  # Textbestätigung nicht durchschlägt.
  WARTEZEIT = 0.4

  def update
    return if Time.now.to_f - @start < WARTEZEIT

    super
  end

  def bestaetigen
    klick(0.7)
    case BEFEHLE[@index]
    when 'Neues Spiel' then neues_spiel
    when 'Fortsetzen' then fortsetzen
    when 'Beenden' then beenden
    end
  end

  def neues_spiel
    if defined?(Game) && Game.respond_to?(:start_game)
      Game.start_game
    else
      verlassen
    end
  end

  def fortsetzen
    if defined?(Game) && Game.respond_to?(:enter_title!)
      # Der Titel bietet die Slotwahl mit Vorschau (Scene_File).
      $scene = nil
      Game.enter_title!
    else
      verlassen
    end
  end

  def beenden
    Rune::App.quit if defined?(Rune::App) && Rune::App.respond_to?(:quit)
  end

  # Esc beendet nicht versehentlich das Spiel, sondern geht zum Titel.
  def zurueck
    fortsetzen
  end

  def draw
    return unless defined?(UI)

    w = Rune::Window.width
    h = Rune::Window.height
    UI.panel(0, 0, w, h, 0x000000, 0.9)
    UI.text(48, 48, titel, UI::ACCENT, 34)
    y = 110
    @text.split("\n").each do |zeile|
      UI.text(48, y, zeile, UI::TEXT, 18)
      y += 26
    end
    y = [y + 24, h - 180].min
    BEFEHLE.each_with_index do |b, i|
      farbe = i == @index ? UI::ACCENT : UI::TEXT
      UI.text(48, y + (i * 30), (i == @index ? '> ' : '  ') + b, farbe, 20)
    end
    UI.text(48, h - 32, '[Enter] Wählen   [Esc] Zum Titel', UI::TEXT_DIM, 14)
  end
end
