#encoding: utf-8
# ============================================================================
#  Scene_Name (A5, XP 059-062) - Namenseingabe als eigenständige Szene.
#
#  XP zeigt ein Zeichenraster, das mit dem Cursor bedient wird - dadurch
#  funktionieren Umlaute und weitere Buchstaben ohne eigene Tastenbelegung.
#  Rune3D übernimmt das: Raster wählen, Enter hängt an, Sonderfelder für
#  Löschen/Fertig/Abbruch. Geschrieben wird über NameInput im Unicode-Modus,
#  damit Länge, Prüfungen und Party.rename dieselben bleiben.
# ============================================================================

class Scene_Name < Scene_Selectable
  # Zeichenraster (XP: Buchstabentabelle). Umlaute/Akzente sind dabei.
  RASTER = [
    'ABCDEFGH',
    'IJKLMNOP',
    'QRSTUVWX',
    'YZÄÖÜßäö',
    'üéèêàçñ0',
    '12345678',
    '9 .,-\'!'
  ].freeze

  SONDER = ['Löschen', 'Fertig', 'Abbruch'].freeze

  attr_reader :zeile, :spalte, :held_id

  def initialize(held_id = nil, max: 12, cancel: true, rueckkehr: nil)
    super(rueckkehr: rueckkehr)
    @held_id = held_id || (defined?(Party) && Party.leader ? Party.leader.id : nil)
    @zeile = 0
    @spalte = 0
    @fertig = false
    @abgebrochen = false
    starten(max, cancel)
  end

  def starten(max, cancel)
    return false unless defined?(NameInput)

    NameInput.start(@held_id, max: max, cancel: cancel, unicode: true)
  end

  def titel = 'Name eingeben'

  def text
    defined?(NameInput) ? NameInput.text.to_s : ''
  end

  def max
    defined?(NameInput) ? NameInput.max.to_i : 12
  end

  def meldung
    defined?(NameInput) ? NameInput.meldung.to_s : @meldung.to_s
  end

  def fertig? = @fertig
  def abgebrochen? = @abgebrochen

  # False = kein Fenster (unbekannter Held); der Aufrufer darf die Szene
  # dann nicht setzen.
  def offen? = defined?(NameInput) ? NameInput.active? : false

  # Raster plus Sonderzeile; `liste` bleibt für die Basis gültig.
  def liste
    RASTER + [SONDER]
  end

  def zeichen
    return nil if @zeile >= RASTER.size

    RASTER[@zeile][@spalte]
  end

  def sonderfeld
    return nil if @zeile < RASTER.size

    SONDER[@spalte]
  end

  def zeilenbreite(zeile = @zeile)
    zeile < RASTER.size ? RASTER[zeile].size : SONDER.size
  end

  # Cursor im Raster: links/rechts in der Zeile, hoch/runter zwischen Zeilen.
  def cursor_bewegen
    breite = zeilenbreite
    if Rune::Input.pressed?(:left)
      @spalte = (@spalte - 1) % breite
      klick
    elsif Rune::Input.pressed?(:right)
      @spalte = (@spalte + 1) % breite
      klick
    elsif Rune::Input.pressed?(:up)
      @zeile = (@zeile - 1) % liste.size
      @spalte = [@spalte, zeilenbreite - 1].min
      klick
    elsif Rune::Input.pressed?(:down)
      @zeile = (@zeile + 1) % liste.size
      @spalte = [@spalte, zeilenbreite - 1].min
      klick
    end
  end

  def bestaetigen
    if (feld = sonderfeld)
      case feld
      when 'Löschen' then loeschen
      when 'Fertig' then uebernehmen
      when 'Abbruch' then abbrechen
      end
      return
    end
    einfuegen(zeichen)
  end

  # Ein Zeichen anhängen (auch direkt von Skripten nutzbar).
  def einfuegen(zeichen)
    return false if zeichen.nil?
    return ablehnen unless defined?(NameInput)

    if NameInput.buchstabe(zeichen)
      klick(0.6)
      true
    else
      ablehnen
      false
    end
  end

  def loeschen
    return ablehnen unless defined?(NameInput)

    NameInput.backspace ? klick : ablehnen
  end

  def uebernehmen
    return ablehnen unless defined?(NameInput)

    if NameInput.bestaetigen
      @fertig = true
      klick(0.8)
      verlassen
    else
      @meldung = NameInput.meldung
      ablehnen
    end
  end

  def abbrechen
    return ablehnen unless defined?(NameInput)

    if NameInput.abbruch
      @abgebrochen = true
      verlassen
    else
      @meldung = NameInput.meldung
      ablehnen
    end
  end

  # Esc löscht ein Zeichen; ist das Feld schon leer, bricht es ab (XP).
  def zurueck
    text.empty? ? abbrechen : loeschen
  end

  def update
    cursor_bewegen
    if Rune::Input.pressed?(:enter)
      bestaetigen
    elsif Rune::Input.pressed?(:backspace)
      loeschen
    elsif Rune::Input.pressed?(:escape)
      zurueck
    end
  end

  def draw
    return unless defined?(UI)

    w = Rune::Window.width
    h = Rune::Window.height
    UI.panel(0, 0, w, h, 0x000000, 0.82)
    UI.text(48, 40, titel, UI::ACCENT, 30)
    held = defined?(Party) ? Party.find(@held_id) : nil
    UI.text(48, 84, "Held: #{held ? held.name : @held_id}", UI::TEXT_DIM, 16)
    UI.text(48, 116, text + '_', UI::ACCENT, 28)
    UI.text(48 + 320, 124, "#{text.size}/#{max}", UI::TEXT_DIM, 16)
    y = 176
    liste.each_with_index do |zeile_text, z|
      zeile_text = zeile_text.is_a?(Array) ? zeile_text : zeile_text.chars
      zeile_text.each_with_index do |c, s|
        aktiv = z == @zeile && s == @spalte
        UI.text(48 + (s * 44), y, c.to_s, aktiv ? UI::ACCENT : UI::TEXT, aktiv ? 24 : 20)
      end
      y += 34
    end
    UI.text(48, h - 56, meldung, UI::TEXT_DIM, 16) unless meldung.empty?
    UI.text(48, h - 32, '[Pfeile] Zeichen   [Enter] Anhängen   [Esc] Löschen/Abbruch',
            UI::TEXT_DIM, 14)
  end
end
