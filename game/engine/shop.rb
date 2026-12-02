#encoding: utf-8
# ============================================================================
#  Shop (Etappe 20e, RPG Maker XP 302 "Shop-Processing").
#
#  XP trennt den Befehl (Game_Temp#shop_goods) vom Fenster (Scene_Shop). Hier
#  macht das Modul die Rechenarbeit, das Fenster zeichnet nur:
#
#    Shop.start([{ 'item' => 'heiltrank', 'price' => 20 },
#                { 'item' => 'rune_blade', 'kind' => 'weapon' }])
#    Shop.active?          # Fenster offen? (Interpreter blockiert solange)
#    Shop.kaufen('heiltrank')
#    Shop.kaufen('rune_blade', typ: :weapon)
#    Shop.verkaufen('heiltrank')
#    Shop.close
#
#  Warentypen (XP 302): 0 Item, 1 Waffe, 2 Rüstung. `kind` im Befehl wählt sie
#  ('weapon'/'armor', ohne Angabe Item). Waffen/Rüstungen liegen in eigenen
#  Sammlungen (Party.equipment_stock), darum gehört der Typ zur Identität einer
#  Ware - ein Item und eine Waffe können dieselbe ID tragen. Die Verkaufsliste
#  nimmt wie XP Window_ShopSell alle drei Sammlungen: Items, Waffen, Rüstungen.
#
#  Preise: `price` im Befehl ist der Ladenpreis und sticht den Datenbankpreis
#  (XP: "Preis" je Ware im Befehl). Verkauf bringt den halben Datenbankpreis
#  (XP: Game_Party#sell_price = price / 2), nie mehr als den Ladenpreis - sonst
#  wäre "kaufen und gleich verkaufen" ein Gold-Generator.
#
#  Der Shop ist absichtlich unbegrenzt (wie XP ohne Lagermenge): Bestand führen
#  wir erst, wenn ein Projekt es braucht (siehe Checkliste 20e).
# ============================================================================

module Shop
  MODI = %i[kaufen verkaufen].freeze

  # XP 302 kennt drei Warentypen (command_302: 0 Item, 1 Waffe, 2 Rüstung).
  # Rune3D führt sie in getrennten Sammlungen mit String-IDs; der Warentyp
  # gehört darum zur Identität einer Ware - eine Waffe und ein Item können
  # dieselbe ID tragen.
  TYPEN = { 'item' => :item, 'weapon' => :weapon, 'armor' => :armor,
            'weapons' => :weapon, 'armors' => :armor }.freeze
  SAMMLUNG = { weapon: 'weapons', armor: 'armors' }.freeze

  @aktiv = false
  @waren = []       # [{ id:, name:, preis:, typ: }] - normalisiert
  @meldung = ''     # letzte Rückmeldung fürs Fenster ("Nicht genug Gold.")
  @modus = :kaufen  # Fenster-Reiter: Warenliste oder Inventar
  @sel = 0          # Cursor im aktuellen Reiter

  class << self
    attr_reader :waren, :meldung, :modus, :sel

    def active? = @aktiv

    # Warenliste normalisieren; unbekannte Items fliegen raus und landen im
    # Issue-Backlog. Eine leere Liste öffnet keinen Shop (XP zeigt dann ein
    # leeres Fenster - hier wäre das nur ein Hänger).
    def start(waren)
      liste = Array(waren).filter_map { |ware| warenung(ware) }
      if liste.empty?
        Rune::Log.warn('Shop: keine gültige Ware im Befehl')
        report('Shop: Befehl ohne gültige Ware')
        @aktiv = false
        @waren = []
        return false
      end
      @waren = liste
      @aktiv = true
      @meldung = ''
      @modus = :kaufen
      @sel = 0
      Rune::Log.info("Shop: #{liste.size} Ware(n) - " +
                     liste.map { |w| "#{w[:name]} #{w[:preis]}" }.join(', '))
      true
    end

    def close
      @aktiv = false
      @waren = []
      @meldung = ''
      @sel = 0
    end

    # --- Fenster-Bedienung (headless prüfbar) --------------------------------
    # Die UI ruft nur diese Methoden; die Rechenarbeit oben bleibt gleich.
    def liste
      @modus == :verkaufen ? verkaufsliste : @waren
    end

    # Inventar als Verkaufsliste. XP Window_ShopSell (048) nimmt alle drei
    # Sammlungen in fester Reihenfolge: Items, dann Waffen, dann Rüstungen -
    # jeweils nur, was der Bestand hergibt.
    def verkaufsliste
      %i[item weapon armor].flat_map do |typ|
        bestand_hash(typ).keys.sort.filter_map do |id|
          next unless defi_fuer(typ, id)

          { id: id, name: name_fuer(typ, id), preis: verkaufspreis(id, typ: typ),
            anzahl: bestand(typ, id), typ: typ }
        end
      end
    end

    def wechsle_modus!
      @modus = @modus == :kaufen ? :verkaufen : :kaufen
      @sel = 0
      @meldung = ''
      @modus
    end

    def hoch
      n = liste.size
      return @sel = 0 if n.zero?
      @sel = (@sel - 1) % n
    end

    def runter
      n = liste.size
      return @sel = 0 if n.zero?
      @sel = (@sel + 1) % n
    end

    # E/Enter: die markierte Ware kaufen bzw. verkaufen.
    def bestaetigen
      ware = liste[@sel]
      if ware.nil?
        @meldung = 'Keine Ware ausgewaehlt.'
        return nil
      end
      typ = ware[:typ] || :item
      @modus == :kaufen ? kaufen(ware[:id], typ: typ) : verkaufen(ware[:id], typ: typ)
    end

    # Esc: erst zurück zu den Waren, dann den Laden verlassen.
    # Rückgabe true = Fenster schließen.
    def zurueck
      if @modus == :verkaufen
        @modus = :kaufen
        @sel = 0
        @meldung = ''
        false
      else
        close
        true
      end
    end

    # Preis, den eine Ware im Laden kostet (Befehlspreis, sonst Datenbank).
    # Ohne typ gilt :item - so bleiben bestehende Aufrufe (auch Projekt-Code)
    # unverändert gültig.
    def kaufpreis(item, typ: :item)
      id = item.to_s
      ware = ware_finden(id, typ)
      return ware[:preis] if ware

      datenbankpreis(typ, id)
    end

    # XP: Game_Party#sell_price (halber Datenbankpreis). Der Ladenpreis deckelt,
    # damit ein teurer Laden nicht zum Gold-Generator beim Wiederverkauf wird.
    def verkaufspreis(item, typ: :item)
      id = item.to_s
      preis = datenbankpreis(typ, id) / 2
      ware = ware_finden(id, typ)
      preis = [preis, ware[:preis] / 2].min if ware
      preis
    end

    # Kauft `anzahl` Stück. Rückgabe: :ok, :unbekannt (keine solche Ware),
    # :kein_gold, :menge (anzahl < 1). typ: :item/:weapon/:armor (XP 302).
    def kaufen(item, anzahl = 1, typ: :item)
      id = item.to_s
      n = anzahl.to_i
      return :menge if n < 1
      return :unbekannt if defi_fuer(typ, id).nil?

      kosten = kaufpreis(id, typ: typ) * n
      if Party.gold < kosten
        @meldung = "Nicht genug Gold (#{kosten} noetig)."
        Rune::Log.warn("Shop: Kauf von #{id} scheitert - #{kosten} Gold fehlen")
        return :kein_gold
      end
      Party.add_gold(-kosten)
      zubuchen(typ, id, n)
      @meldung = "#{name_fuer(typ, id)} gekauft (#{kosten} Gold)."
      Rune::Log.info("Shop: #{n}x #{typ} #{id} gekauft (#{kosten} Gold)")
      :ok
    end

    # Verkauft `anzahl` Stück aus dem Inventar. Rückgabe: :ok, :unbekannt,
    # :kein_item (nicht im Inventar), :menge.
    def verkaufen(item, anzahl = 1, typ: :item)
      id = item.to_s
      n = anzahl.to_i
      return :menge if n < 1
      return :unbekannt if defi_fuer(typ, id).nil?

      if bestand(typ, id) < n
        @meldung = "Nicht genug im Inventar (#{id})."
        Rune::Log.warn("Shop: Verkauf von #{id} scheitert - nur #{bestand(typ, id)} im Inventar")
        return :kein_item
      end
      abbuchen(typ, id, n)
      erloes = verkaufspreis(id, typ: typ) * n
      Party.add_gold(erloes)
      @meldung = "#{name_fuer(typ, id)} verkauft (+#{erloes} Gold)."
      Rune::Log.info("Shop: #{n}x #{typ} #{id} verkauft (#{erloes} Gold)")
      :ok
    end

    private

    def warenung(ware)
      return nil unless ware.is_a?(Hash)

      typ = TYPEN[ware['kind'].to_s.strip.downcase] || :item
      id = ware['item'].to_s.strip
      return nil if id.empty?

      if defi_fuer(typ, id).nil?
        Rune::Log.warn("Shop: #{typ} '#{id}' nicht in database.json")
        report("Shop: #{typ} '#{id}' nicht in database.json")
        return nil
      end
      { id: id, name: name_fuer(typ, id), preis: preis_aus(ware, typ, id), typ: typ }
    end

    def preis_aus(ware, typ, id)
      wert = ware['price']
      return wert.to_i if wert.is_a?(Numeric)
      return wert.to_i unless wert.to_s.strip.empty?

      datenbankpreis(typ, id)
    end

    def datenbankpreis(typ, id)
      defi = defi_fuer(typ, id)
      preis = defi && defi['price']
      return preis.to_i if preis.is_a?(Numeric)

      preis.to_s.strip.empty? ? 0 : preis.to_i
    end

    # --- Eine Wahrheit pro Sammlung -----------------------------------------
    # Items liegen in Party.items, Waffen/Rüstungen in Party.equipment_stock.
    # Alle Zugriffe laufen über diese Helfer, damit keine zweite Zählweise
    # entsteht (XP: item_number/weapon_number/armor_number).
    def ware_finden(id, typ)
      @waren.find { |w| w[:id] == id && (w[:typ] || :item) == typ }
    end

    def defi_fuer(typ, id)
      return Party.item_def(id) if typ == :item

      Party.equipment_def(SAMMLUNG[typ], id)
    end

    def name_fuer(typ, id)
      defi = defi_fuer(typ, id)
      (defi && defi['name']) || id.to_s
    end

    def bestand_hash(typ)
      typ == :item ? Party.items : Party.equipment_stock(SAMMLUNG[typ])
    end

    def bestand(typ, id)
      return Party.item_count(id) if typ == :item

      Party.equipment_count(SAMMLUNG[typ], id)
    end

    def zubuchen(typ, id, n)
      return Party.add_item(id, n) if typ == :item

      Party.change_equipment_stock(SAMMLUNG[typ], id, n, operation: 'add')
    end

    def abbuchen(typ, id, n)
      return Party.take_item(id, n) if typ == :item

      Party.change_equipment_stock(SAMMLUNG[typ], id, n, operation: 'subtract')
    end

    def report(text)
      Issues.report('Shop', text) if defined?(Issues) && Issues.respond_to?(:report)
    end
  end
end
