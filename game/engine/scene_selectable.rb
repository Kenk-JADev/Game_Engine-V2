#encoding: utf-8
# ============================================================================
#  Scene_Selectable - gemeinsame Basis der Menü-Szenen (A5).
#
#  XP führt Item/Skill/Equip/Status als eigene Szenen mit Window_Selectable.
#  Rune3D bildet das auf Scene_Base ab: ein Frame = ein update, kein
#  blockierender Loop. Diese Basis liefert Listenführung (Cursor, Umbruch),
#  Bestätigen/Zurück und das Anhalten der Welt, solange eine Menü-Szene offen
#  ist. Projekt-Skripte dürfen jede Szene überschreiben oder $scene direkt
#  setzen - genau wie bei Scene_Title/Scene_File.
#
#  Unterklassen überschreiben `liste` (Einträge) und `bestaetigen`/`zurueck`.
# ============================================================================

class Scene_Selectable < Scene_Base
  attr_reader :index, :meldung

  # `rueckkehr` ist die Szene, zu der Esc zurückführt (Standard: Karte).
  def initialize(rueckkehr: nil)
    super()
    @index = 0
    @rueckkehr = rueckkehr
    @meldung = nil
    welt_anhalten
  end

  # ------------------------------------------------------------- Listenführung
  # Einträge der aktuellen Liste; Unterklassen liefern Texte oder Hashes.
  def liste
    []
  end

  def eintrag
    liste[@index]
  end

  def anzahl
    liste.size
  end

  # Cursor auf einen gültigen Platz klemmen (Liste kann schrumpfen).
  def cursor_klemmen!
    n = anzahl
    @index = 0 if n.zero?
    @index = [[@index, 0].max, n - 1].min if n.positive?
    @index
  end

  def cursor_bewegen
    n = anzahl
    return if n.zero?

    if Rune::Input.pressed?(:up)
      @index = (@index - 1) % n
      klick
    elsif Rune::Input.pressed?(:down)
      @index = (@index + 1) % n
      klick
    end
    cursor_klemmen!
  end

  # B5: ein gepflegter Cursor-/Abbruch-Klang (System-Register) ersetzt den
  # eingebauten Klang samt Lautstärke; ohne Pflege bleibt alles wie bisher.
  def klick(laut = 0.5)
    return unless defined?(Rune::Sound)

    gepflegt = defined?(SystemSettings) ? SystemSettings.klang('cursor_se') : nil
    gepflegt ? Rune::Sound.play(gepflegt[0], gepflegt[1]) : Rune::Sound.play('klick', laut)
  end

  def ablehnen
    return unless defined?(Rune::Sound)

    gepflegt = defined?(SystemSettings) ? SystemSettings.klang('cancel_se') : nil
    gepflegt ? Rune::Sound.play(gepflegt[0], gepflegt[1]) : Rune::Sound.play('ablehnen', 0.6)
  end

  # ---------------------------------------------------------------- Lebenslauf
  def update
    cursor_bewegen
    if Rune::Input.pressed?(:enter) || Rune::Input.pressed?(:e) ||
       Rune::Input.pressed?(:space)
      bestaetigen
    elsif Rune::Input.pressed?(:escape)
      zurueck
    end
  end

  def bestaetigen; end

  # Esc: Standard ist das Verlassen der Szene. Unterklassen mit mehreren
  # Ebenen überschreiben das und rufen `verlassen` erst ganz unten.
  def zurueck
    verlassen
  end

  def verlassen
    welt_fortsetzen
    $scene = @rueckkehr || (defined?(Scene_Map) ? Scene_Map.new : nil)
  end

  # Eine Menü-Szene friert die Welt ein (wie das Esc-Menü) und gibt den
  # Zeiger frei. Beim Verlassen wird der Zustand zurückgegeben.
  def welt_anhalten
    Rune::Simulation.paused = true if defined?(Rune::Simulation)
    Rune::Input.capture = false if defined?(Rune::Input) && Rune::Input.respond_to?(:capture=)
  end

  def welt_fortsetzen
    if defined?(Rune::Simulation)
      kampf = defined?(Battle) && Battle.respond_to?(:active?) && Battle.active?
      Rune::Simulation.paused = kampf
    end
    Rune::Input.capture = true if defined?(Rune::Input) && Rune::Input.respond_to?(:capture=)
  end

  # ------------------------------------------------------------------- Anzeige
  # Gemeinsamer Rahmen: Titel, Liste, Meldung, Fußzeile. Unterklassen dürfen
  # komplett eigenes draw schreiben.
  def titel
    self.class.name.to_s.sub('Scene_', '')
  end

  def listen_texte
    liste.map { |e| e.is_a?(Hash) ? (e['label'] || e[:label]).to_s : e.to_s }
  end

  def draw
    return unless defined?(UI)

    w = Rune::Window.width
    h = Rune::Window.height
    UI.panel(0, 0, w, h, 0x000000, 0.72)
    UI.text(48, 40, titel, UI::ACCENT, 30)
    zeilen = listen_texte
    if zeilen.empty?
      UI.text(48, 110, @meldung || 'Leer', UI::TEXT_DIM, 18)
    else
      zeilen.each_with_index do |text, i|
        farbe = i == @index ? UI::ACCENT : UI::TEXT
        UI.text(48, 110 + (i * 26), (i == @index ? '> ' : '  ') + text, farbe, 18)
      end
    end
    UI.text(48, h - 56, @meldung.to_s, UI::TEXT_DIM, 16) if @meldung
    UI.text(48, h - 32, '[Enter] Wählen   [Esc] Zurück', UI::TEXT_DIM, 14)
  end
end
