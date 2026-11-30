#encoding: utf-8
# ============================================================================
#  Scene_Debug (A5) - Debug-Szene für Schalter, Variablen, Items und Party.
#
#  XP hat keinen eigenen Debug-Bildschirm (nur den Testkampf); Rune3D legt
#  ihn als Entwicklungs-Hilfe an: Register wählen, Werte direkt verändern,
#  sofort sehen was passiert. Alles läuft über die echten Module
#  (GameState/Party), damit kein zweiter Wahrheitszustand entsteht.
#
#  Erreichbar über Scene_Menu (wenn die Klasse geladen ist) oder direkt per
#  `$scene = Scene_Debug.new`. Projekt-Skripte dürfen sie überschreiben.
# ============================================================================

class Scene_Debug < Scene_Selectable
  REGISTER = %w[Schalter Variablen Items Gold Party].freeze
  SCHRITT = 10

  attr_reader :register, :ebene

  def initialize(rueckkehr: nil)
    super
    @register = 0
    @ebene = :register
    @index = 0
  end

  def titel
    @ebene == :register ? 'Debug' : "Debug — #{REGISTER[@register]}"
  end

  def schalter_namen
    defined?(GameState) ? GameState.snapshot['switches'].keys.sort : []
  end

  def variablen_namen
    defined?(GameState) ? GameState.snapshot['variables'].keys.sort : []
  end

  def item_ids
    return [] unless defined?(::Database) && ::Database.respond_to?(:database)
    db = ::Database.database
    return [] unless db.is_a?(Hash)

    Array(db['items']).filter_map { |h| h['id'].to_s if h.is_a?(Hash) && h['id'] }
  end

  def liste
    return REGISTER if @ebene == :register

    case REGISTER[@register]
    when 'Schalter' then schalter_namen
    when 'Variablen' then variablen_namen
    when 'Items' then item_ids
    when 'Party' then defined?(Party) ? Party.actors : []
    else ['Gold ändern']
    end
  end

  def listen_texte
    if @ebene == :register
      return REGISTER.map do |name|
        menge = case name
                when 'Schalter' then schalter_namen.size
                when 'Variablen' then variablen_namen.size
                when 'Items' then item_ids.size
                when 'Party' then (defined?(Party) ? Party.actors.size : 0)
                else Party.gold
                end
        "#{name}  (#{menge})"
      end
    end
    case REGISTER[@register]
    when 'Schalter'
      schalter_namen.map { |n| "#{n}: #{GameState.switch(n) ? 'EIN' : 'aus'}" }
    when 'Variablen'
      variablen_namen.map { |n| "#{n} = #{GameState.variable(n)}" }
    when 'Items'
      item_ids.map { |id| "#{Party.item_name(id)}  x#{Party.item_count(id)}" }
    when 'Party'
      Party.actors.map { |a| "#{a.name}  Lv #{a.level}  HP #{a.hp}/#{a.max_hp}" }
    else
      ["Gold: #{Party.gold}   [Links/Rechts] ±#{SCHRITT}"]
    end
  end

  def bestaetigen
    if @ebene == :register
      @register = @index
      @ebene = :werte
      @index = 0
      @meldung = nil
      return klick
    end
    case REGISTER[@register]
    when 'Schalter'
      name = schalter_namen[@index]
      return ablehnen if name.nil?

      GameState.toggle_switch(name)
      @meldung = "#{name} = #{GameState.switch(name) ? 'EIN' : 'aus'}"
      klick(0.7)
    when 'Variablen'
      aendern(SCHRITT)
    when 'Items'
      id = item_ids[@index]
      return ablehnen if id.nil?

      Party.add_item(id, 1)
      @meldung = "#{Party.item_name(id)} x#{Party.item_count(id)}"
      klick(0.7)
    when 'Party'
      held = Party.actors[@index]
      return ablehnen if held.nil?

      Party.heal_all
      @meldung = 'Party geheilt'
      klick(0.7)
    else
      aendern(SCHRITT, gold: true)
    end
  end

  # Links/Rechts verändert Zahlenwerte (Variable, Gold) bzw. nimmt Items weg.
  def cursor_bewegen
    if @ebene == :werte && (Rune::Input.pressed?(:left) || Rune::Input.pressed?(:right))
      richtung = Rune::Input.pressed?(:left) ? -1 : 1
      case REGISTER[@register]
      when 'Variablen' then aendern(SCHRITT * richtung)
      when 'Gold' then aendern(SCHRITT * richtung, gold: true)
      when 'Items'
        id = item_ids[@index]
        if id && richtung.negative?
          Party.take_item(id, 1)
          @meldung = "#{Party.item_name(id)} x#{Party.item_count(id)}"
        end
      end
      return klick
    end
    super
  end

  def aendern(betrag, gold: false)
    if gold
      Party.add_gold(betrag)
      @meldung = "Gold: #{Party.gold}"
    else
      name = variablen_namen[@index]
      return ablehnen if name.nil?

      GameState.add_variable(name, betrag)
      @meldung = "#{name} = #{GameState.variable(name)}"
    end
    klick(0.7)
  end

  def zurueck
    if @ebene == :werte
      @ebene = :register
      @index = @register
      @meldung = nil
      klick
    else
      verlassen
    end
  end
end
