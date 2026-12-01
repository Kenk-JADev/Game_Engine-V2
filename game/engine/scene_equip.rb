#encoding: utf-8
# ============================================================================
#  Scene_Equip (A5, XP 052-055) - Ausrüstung anlegen und wechseln.
#
#  Drei Ebenen: Held, Slot (Waffe/Rüstung/Accessoire), Stück aus dem Bestand.
#  Angelegt wird über Party.change_equipment - dieselbe Logik wie der
#  Event-Befehl `equipment`. Der Bestand bleibt dabei unberührt (ihn führt
#  `change_equipment_stock`); die Liste zeigt Lager UND angelegte Stücke,
#  damit Wechseln und Ablegen möglich sind.
# ============================================================================

class Scene_Equip < Scene_Selectable
  SLOTS = %w[weapon armor accessory].freeze
  SLOT_LABELS = { 'weapon' => 'Waffe', 'armor' => 'Rüstung',
                  'accessory' => 'Accessoire' }.freeze

  attr_reader :ebene, :held_index, :slot_index

  def initialize(rueckkehr: nil)
    super
    @ebene = :held
    @held_index = 0
    @slot_index = 0
  end

  def titel = 'Ausrüstung'

  def helden
    defined?(Party) ? Party.actors : []
  end

  def held
    helden[@ebene == :held ? @index : @held_index]
  end

  def slot
    SLOTS[@ebene == :slot ? @index : @slot_index]
  end

  # Bestand plus das aktuell angelegte Stück (damit Ablegen möglich ist).
  def stuecke(held, slot)
    return [] if held.nil? || slot.nil?

    sammlung = slot == 'weapon' ? 'weapons' : 'armors'
    db = defined?(::Database) && ::Database.respond_to?(:database) ? ::Database.database : {}
    liste = Array(db.is_a?(Hash) ? db[sammlung] : []).filter_map do |h|
      next unless h.is_a?(Hash)
      id = h['id'].to_s
      next if id.empty?
      next unless Party.equipment_count(sammlung, id, include_equipment: true).positive?
      # B5: nur anbieten, was Klasse und gepflegter Rüstungsplatz erlauben —
      # sonst zeigt die Liste Stücke an, die change_equipment ablehnt.
      next unless Party.equipment_allowed?(held, sammlung, h)
      if sammlung == 'armors'
        erwartet = Party.armor_slot(h)
        next if erwartet && erwartet != slot
      end

      h
    end
    liste
  end

  def liste
    case @ebene
    when :held then helden
    when :slot then SLOTS
    else stuecke(held, slot)
    end
  end

  def listen_texte
    case @ebene
    when :held
      helden.map { |a| a.name.to_s }
    when :slot
      SLOTS.map do |s|
        id = held ? held.equipment[s] : nil
        name = id.to_s.empty? ? '—' : (Battle.equipment_def(s, id) || {})['name'] || id
        "#{SLOT_LABELS[s]}: #{name}"
      end
    else
      stuecke(held, slot).map do |h|
        angelegt = held && held.equipment[slot].to_s == h['id'].to_s
        "#{angelegt ? '(angelegt) ' : ''}#{h['name'] || h['id']}#{wert_text(h)}"
      end
    end
  end

  def wert_text(defi)
    teile = []
    teile << "ATK +#{defi['atk']}" if defi['atk'].to_i.positive?
    teile << "DEF +#{(defi['def'].to_i + defi['pdef'].to_i)}" if (defi['def'].to_i + defi['pdef'].to_i).positive?
    teile << "EVA +#{defi['eva']}" if defi['eva'].to_i.positive?
    teile.empty? ? '' : "   #{teile.join('  ')}"
  end

  def bestaetigen
    case @ebene
    when :held
      return ablehnen if held.nil?

      @held_index = @index
      @ebene = :slot
      @index = 0
      @meldung = nil
      klick
    when :slot
      @slot_index = @index
      if stuecke(held, slot).empty?
        @meldung = "Kein #{SLOT_LABELS[slot]} im Bestand"
        return ablehnen
      end
      @ebene = :stueck
      @index = 0
      @meldung = nil
      klick
    else
      anlegen
    end
  end

  def anlegen
    defi = stuecke(held, slot)[@index]
    return if defi.nil? || held.nil?

    id = defi['id'].to_s
    aktuell = held.equipment[slot].to_s
    if aktuell == id
      # Dasselbe Stück noch einmal wählen legt es ab (XP: Slot leeren).
      Party.change_equipment(held.id, slot, '')
      @meldung = "#{SLOT_LABELS[slot]} abgelegt"
    else
      ergebnis = Party.change_equipment(held.id, slot, id)
      @meldung = case ergebnis
                 when :ok then "#{defi['name'] || id} angelegt"
                 when :klasse_verboten then "#{defi['name'] || id}: die Klasse erlaubt das nicht"
                 when :slot_passt_nicht then "#{defi['name'] || id} passt nicht auf #{SLOT_LABELS[slot]}"
                 else "#{defi['name'] || id} konnte nicht angelegt werden"
                 end
    end
    klick(0.7)
    @ebene = :slot
    @index = @slot_index
    cursor_klemmen!
  end

  def zurueck
    case @ebene
    when :stueck
      @ebene = :slot
      @index = @slot_index
      @meldung = nil
      klick
    when :slot
      @ebene = :held
      @index = @held_index
      @meldung = nil
      cursor_klemmen!
      klick
    else
      verlassen
    end
  end
end
