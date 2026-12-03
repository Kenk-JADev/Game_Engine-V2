#encoding: utf-8
# ============================================================================
#  Scene_Shop (A5, XP 063-066) - Laden als eigenständige Szene.
#
#  Die Rechenarbeit bleibt im getesteten Shop-Modul (Preise, Gold, Bestand,
#  Verkaufserlös); diese Szene ist die skript-überschreibbare Hülle mit
#  Reitern Kaufen/Verkaufen. Damit können Projekt-Skripte das Aussehen und
#  die Bedienung ersetzen, ohne die Handelslogik anzufassen.
# ============================================================================

class Scene_Shop < Scene_Selectable
  attr_reader :modus

  def initialize(waren = [], rueckkehr: nil)
    super(rueckkehr: rueckkehr)
    @modus = :kaufen
    @offen = defined?(Shop) ? Shop.start(waren) : false
    @meldung = nil
  end

  def titel
    @modus == :verkaufen ? 'Laden — Verkaufen' : 'Laden — Kaufen'
  end

  def offen? = @offen

  def waren
    defined?(Shop) ? Shop.liste : []
  end

  def liste = waren

  def index
    defined?(Shop) ? Shop.sel.to_i : 0
  end

  def listen_texte
    waren.map do |ware|
      typ = ware[:typ] || :item
      preis = if @modus == :verkaufen
                Shop.verkaufspreis(ware[:id], typ: typ)
              else
                Shop.kaufpreis(ware[:id], typ: typ)
              end
      menge = @modus == :verkaufen ? "  x#{ware[:anzahl].to_i}" : ''
      "#{ware[:name]}#{menge}   #{preis} G"
    end
  end

  # Cursor liegt im Shop-Modul, damit Fenster und Szene denselben Stand haben.
  def cursor_bewegen
    return unless defined?(Shop)

    if Rune::Input.pressed?(:up)
      Shop.hoch
      klick
    elsif Rune::Input.pressed?(:down)
      Shop.runter
      klick
    elsif Rune::Input.pressed?(:left) || Rune::Input.pressed?(:right)
      @modus = Shop.wechsle_modus!
      klick
    end
  end

  def bestaetigen
    return ablehnen unless defined?(Shop)

    ergebnis = Shop.bestaetigen
    @meldung = Shop.meldung.to_s
    ergebnis == :ok ? klick(0.7) : ablehnen
    ergebnis
  end

  def zurueck
    return verlassen unless defined?(Shop)

    if Shop.zurueck
      verlassen
    else
      @modus = Shop.modus
      @meldung = nil
      klick
    end
  end

  def verlassen
    Shop.close if defined?(Shop) && Shop.active?
    super
  end

  def draw
    super
    return unless defined?(UI) && defined?(Party)

    UI.text(Rune::Window.width - 260, 48, "Gold: #{Party.gold}", UI::TEXT, 18)
    UI.text(48, 76, '[Links/Rechts] Kaufen/Verkaufen', UI::TEXT_DIM, 14)
  end
end
