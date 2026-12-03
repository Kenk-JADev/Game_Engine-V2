#encoding: utf-8
# ============================================================================
#  Scene_Item (A5, XP 045-047) - Gegenstände außerhalb des Kampfes benutzen.
#
#  Zwei Ebenen wie in XP: Gegenstandsliste, dann Zielwahl unter den Helden.
#  Die Wirkung läuft über Party.use_item (dieselbe Logik wie im Kampf und wie
#  beim Event-Befehl `item`), damit Spielstand und Anzeige gleich bleiben.
#  Projekt-Skripte dürfen die Klasse überschreiben.
# ============================================================================

class Scene_Item < Scene_Selectable
  attr_reader :ebene, :item_index

  def initialize(rueckkehr: nil)
    super
    @ebene = :item
    @item_index = 0
  end

  def titel = 'Gegenstände'

  # XP zeigt nur benutzbare Gegenstände, die die Party wirklich besitzt.
  def item_ids
    return [] unless defined?(::Database) && ::Database.respond_to?(:database)
    db = ::Database.database
    return [] unless db.is_a?(Hash)

    Array(db['items']).filter_map do |h|
      next unless h.is_a?(Hash)
      id = h['id'].to_s
      next if id.empty?
      next unless Party.item_count(id).positive? && Party.usable_item?(id)

      id
    end
  end

  def helden
    defined?(Party) ? Party.actors : []
  end

  def liste
    @ebene == :item ? item_ids : helden
  end

  def gewaehltes_item
    item_ids[@index]
  end

  def gewaehltes_ziel
    helden[@index]
  end

  def listen_texte
    if @ebene == :item
      item_ids.map { |id| "#{Party.item_name(id)}  x#{Party.item_count(id)}" }
    else
      helden.map { |a| "#{a.name}  HP #{a.hp}/#{a.max_hp}  MP #{a.mp}/#{a.max_mp}" }
    end
  end

  def bestaetigen
    if @ebene == :item
      id = gewaehltes_item
      if id.nil?
        @meldung = 'Keine verwendbaren Gegenstände'
        return ablehnen
      end
      @item_index = @index
      @ebene = :ziel
      @index = 0
      @meldung = nil
      klick
    else
      benutzen
    end
  end

  # Wirkung auf das gewählte Ziel; nicht anwendbare Ziele lehnen ab, ohne
  # den Gegenstand zu verbrauchen (XP: Scene_Item prüft die Anwendbarkeit).
  def benutzen
    id = item_ids[@item_index]
    ziel = gewaehltes_ziel
    return zurueck if id.nil? || ziel.nil?

    unless Party.item_applicable?(id, ziel)
      @meldung = "#{Party.item_name(id)} wirkt nicht auf #{ziel.name}"
      return ablehnen
    end
    unless Party.use_item(id, target: ziel)
      @meldung = 'Das hatte keine Wirkung'
      return ablehnen
    end
    @meldung = "#{ziel.name}: #{Party.item_name(id)} benutzt"
    klick(0.7)
    # Aufgebraucht: zurück zur Liste, damit der Cursor nicht ins Leere zeigt.
    if Party.item_count(id).zero?
      @ebene = :item
      @index = @item_index
      cursor_klemmen!
    end
  end

  def zurueck
    if @ebene == :ziel
      @ebene = :item
      @index = @item_index
      @meldung = nil
      cursor_klemmen!
      klick
    else
      verlassen
    end
  end
end
