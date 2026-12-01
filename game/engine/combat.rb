#encoding: utf-8
# ============================================================================
#  combat.rb - XP-getreue Kampfmathematik (Backend, Etappe A6).
#
#  Reine Rechenregeln ohne Engine-Zustand: Element-/Zustandsränge, Treffer-
#  und Ausweichchance, Streuung (variance) und die Ableitung der XP-Parameter
#  (Str/Dex/Agi/Int -> Atk/Pdef/Mdef/Hit/Eva). Damit bleiben die Zahlen in
#  battle.rb lesbar und sind einzeln testbar.
#
#  XP-Referenzen:
#    Game_Battler#element_rate / #elements_max_rate  (element_ranks)
#    Game_Battler#state_rate                         (state_ranks)
#    Game_Battler#skill_effect / #attack_effect      (hit, eva, variance)
#    Game_Actor#base_atk/base_pdef/base_mdef/base_eva (Ausruestung)
#
#  Ränge werden wie im XP-Editor als Buchstaben A..F geführt. Die Datenbank
#  darf zusätzlich Prozentzahlen schreiben; beides wird akzeptiert.
# ============================================================================

module Combat
  # XP: element_ranks - A = 200 % (schwach), C = 100 % (normal),
  # E = 0 % (immun), F = -100 % (absorbiert/heilt).
  ELEMENT_RANKS = { 'A' => 200, 'B' => 150, 'C' => 100, 'D' => 50,
                    'E' => 0, 'F' => -100 }.freeze

  # XP: state_ranks - A = 100 % (wirkt immer) bis F = 0 % (immun).
  STATE_RANKS = { 'A' => 100, 'B' => 80, 'C' => 60, 'D' => 40,
                  'E' => 20, 'F' => 0 }.freeze

  # Ein Rang darf als Buchstabe ("A"), als Prozentzahl (200) oder als
  # XP-Table-Index (1..6) geschrieben sein. Unbekannt/fehlend = neutral.
  def self.rank_prozent(wert, tabelle, neutral)
    return neutral if wert.nil?
    if wert.is_a?(String)
      key = wert.strip.upcase
      return tabelle[key] if tabelle.key?(key)
      return wert.to_i if wert.match?(/\A-?\d+\z/)
      return neutral
    end
    zahl = wert.to_i
    return tabelle.values[zahl - 1] if zahl.between?(1, 6)
    zahl
  end

  def self.rang_aus(defi, feld, schluessel, tabelle, neutral)
    return neutral if schluessel.nil? || schluessel.to_s.empty?
    rang = defi.is_a?(Hash) ? defi[feld] : nil
    return neutral unless rang.is_a?(Hash)
    rank_prozent(rang[schluessel.to_s] || rang[schluessel.to_sym], tabelle, neutral)
  end

  # Elementrang eines Zieles in Prozent (XP: element_rate).
  def self.element_rate(defi, element)
    rang_aus(defi, 'element_ranks', element, ELEMENT_RANKS, 100)
  end

  # XP: elements_max_rate - bei mehreren Elementen gilt der höchste Satz
  # (die beste Wirkung), nicht das Produkt.
  def self.elements_rate(defi, elemente)
    liste = Array(elemente).flatten.compact.map(&:to_s).reject(&:empty?)
    return 100 if liste.empty?
    liste.map { |e| element_rate(defi, e) }.max
  end

  # Zustandsrang eines Zieles in Prozent (XP: state_rate).
  def self.state_rate(defi, state_id)
    rang_aus(defi, 'state_ranks', state_id, STATE_RANKS, 100)
  end

  # XP: variance - Streuung um den Mittelwert. `variance` ist die prozentuale
  # Amplitude (XP-Default 15). 0/negativ = keine Streuung. `wurf` (0.0..1.0)
  # macht die Streuung deterministisch testbar.
  def self.streuung(wert, variance, wurf = nil)
    betrag = wert.to_f
    prozent = variance.to_i
    return betrag.round if prozent <= 0 || betrag.abs < 1
    amplitude = (betrag.abs * prozent / 100.0).round
    return betrag.round if amplitude.zero?
    anteil = wurf.nil? ? rand : [[wurf.to_f, 0.0].max, 1.0].min
    # XP: rand(amplitude * 2 + 1) liefert 0..2*amplitude - der Anteil 1.0
    # darf deshalb nicht einen Schritt zu weit gehen.
    schritt = [(anteil * (amplitude * 2 + 1)).to_i, amplitude * 2].min
    (betrag + schritt - amplitude).round
  end

  # Prozentwurf 0..99. `wurf` darf ein Anteil (0.0..1.0) oder 0..99 sein;
  # nil würfelt echt.
  def self.wurf_prozent(wurf)
    return rand(100) if wurf.nil?
    zahl = wurf.to_f
    zahl *= 100.0 if zahl <= 1.0
    [[zahl.to_i, 0].max, 99].min
  end

  def self.prozent(wert)
    [[wert.to_i, 0].max, 100].min
  end

  # XP: Trefferprobe. Erst die Erfolgsrate der Fertigkeit (`hit`), dann die
  # Treffergenauigkeit des Anwenders. `wurf` darf ein Einzelwert (für beide
  # Proben) oder ein Paar [Erfolgswurf, Trefferwurf] sein.
  def self.trifft?(anwender_hit, fertigkeit_hit = 100, wurf = nil)
    erfolg = prozent(fertigkeit_hit)
    genauigkeit = prozent(anwender_hit)
    return false if erfolg <= 0 || genauigkeit <= 0
    w_erfolg, w_treffer = wurf.is_a?(Array) ? wurf : [wurf, wurf]
    return false if wurf_prozent(w_erfolg) >= erfolg
    wurf_prozent(w_treffer) < genauigkeit
  end

  # XP: Ausweichen - nur bei körperlichen Angriffen/Fertigkeiten. Der
  # Ausweichwert des Zieles zählt vierfach (XP: 4 * eva), gedeckelt auf 100.
  def self.ausweichen?(eva, koerperlich: true, wurf: nil)
    return false unless koerperlich
    chance = [[eva.to_i * 4, 0].max, 100].min
    return false if chance <= 0
    wurf_prozent(wurf) < chance
  end

  # ---------------------------------------------------------------- Parameter
  # XP leitet die Kampfwerte aus Str/Dex/Agi/Int plus Ausrüstung ab. Die
  # Rune3D-Datenbank führt atk/def/spi/agi direkt; fehlen die XP-Grundwerte,
  # werden sie daraus zurückgerechnet. So tragen beide Datenformen.
  #
  #   atk  = Waffen-atk + Str/2 + Ausrüstungs-atk
  #   pdef = Summe Rüstungs-pdef/def
  #   mdef = Summe Rüstungs-mdef + Int/2
  #   hit  = 100 (XP: base_hit; Zustände senken über hit_rate)
  #   eva  = Rüstungs-eva bzw. Gegner-eva (XP: base_eva - NICHT aus Agi)
  def self.grundwert(defi, name, default = 0)
    return default unless defi.is_a?(Hash)
    wert = defi[name.to_s]
    wert.nil? ? default : wert.to_i
  end

  # B5: Kampfposition der Klasse (F9 -> Klassen -> position). Sie dämpft
  # eingehenden KÖRPERLICHEN Schaden: vorn voll, hinten deutlich weniger.
  # Ohne gepflegte Position gilt 100 %, alte Datenbanken bleiben unverändert.
  POSITIONS_SCHUTZ = { 'front' => 100, 'middle' => 85, 'back' => 70 }.freeze

  def self.positions_schutz(position)
    POSITIONS_SCHUTZ[position.to_s.strip.downcase] || 100
  end

  # Ausrüstungsteile als Definitions-Hashes; `nachschlagen` ist ein
  # Callable(kind, id) -> Hash (z. B. Party.equipment_def).
  def self.ausruestung(defi, &nachschlagen)
    return [] unless defi.is_a?(Hash) && nachschlagen
    belegung = defi['equipment']
    return [] unless belegung.is_a?(Hash)
    belegung.filter_map do |art, id|
      next if id.nil? || id.to_s.empty?
      teil = nachschlagen.call(art.to_s, id.to_s)
      next unless teil.is_a?(Hash)
      # Der Platz wird unter einem eigenen Schlüssel mitgegeben: er ist
      # zuverlässig, das Datenfeld `kind` nicht (F9 pflegt dort die Waffenart
      # sword/axe/…). Das Datenfeld `slot` der Rüstung bleibt unangetastet.
      teil.merge('equip_slot' => art.to_s)
    end
  end

  # B5: Eine Waffe erkennt man am PLATZ. Altdaten mit kind = "weapon" bleiben
  # gültig; eine im Editor angelegte Waffe hat kind = "sword" und wirkt trotzdem.
  def self.waffe?(teil)
    return false unless teil.is_a?(Hash)
    teil['equip_slot'].to_s == 'weapon' || teil['kind'].to_s == 'weapon'
  end

  # Summe eines Ausrüstungsfelds. `alternativen` greifen nur, wenn das Feld
  # fehlt: F9 pflegt spi/agi, XP-Daten int_plus/agi_plus — beide wirken.
  def self.ausruestung_summe(teile, feld, *alternativen)
    teile.sum do |teil|
      next 0 unless teil.is_a?(Hash)
      wert = teil[feld.to_s]
      alternativen.each { |alt| wert = teil[alt.to_s] if wert.nil? }
      wert.to_i
    end
  end

  # Abgeleitete Kampfwerte eines Helden/Gegners als Hash.
  def self.parameter(defi, &nachschlagen)
    teile = ausruestung(defi, &nachschlagen)
    str = grundwert(defi, 'str', grundwert(defi, 'atk', 10) * 2)
    dex = grundwert(defi, 'dex', grundwert(defi, 'agi', 8) * 2)
    agi = grundwert(defi, 'agi', 8)
    int = grundwert(defi, 'int', grundwert(defi, 'spi', 5) * 2)
    str += ausruestung_summe(teile, 'str_plus', 'str')
    dex += ausruestung_summe(teile, 'dex_plus', 'dex')
    agi += ausruestung_summe(teile, 'agi_plus', 'agi')
    int += ausruestung_summe(teile, 'int_plus', 'spi')

    waffe = teile.find { |t| waffe?(t) }
    atk_basis = waffe ? waffe['atk'].to_i : grundwert(defi, 'atk', 0)
    {
      'str' => str, 'dex' => dex, 'agi' => agi, 'int' => int,
      'atk' => atk_basis + (str / 2) + ausruestung_summe(teile, 'atk'),
      'pdef' => ausruestung_summe(teile, 'pdef') + ausruestung_summe(teile, 'def'),
      'mdef' => ausruestung_summe(teile, 'mdef') + (int / 2),
      'hit' => grundwert(defi, 'hit', 100),
      'eva' => grundwert(defi, 'eva', 0) + ausruestung_summe(teile, 'eva')
    }
  end

  # Additive Ausrüstungs-Boni für das Rune3D-Modell: die Datenbank führt
  # atk/def/spi/agi bereits direkt, die Ausrüstung kommt obendrauf (statt die
  # Basis zu ersetzen). Ohne Ausrüstung ist jeder Bonus 0.
  def self.ausruestung_boni(defi, &nachschlagen)
    teile = ausruestung(defi, &nachschlagen)
    {
      'atk' => ausruestung_summe(teile, 'atk') + (ausruestung_summe(teile, 'str_plus', 'str') / 2),
      'def' => ausruestung_summe(teile, 'pdef') + ausruestung_summe(teile, 'def'),
      'spi' => ausruestung_summe(teile, 'mdef') + (ausruestung_summe(teile, 'int_plus', 'spi') / 2),
      'agi' => ausruestung_summe(teile, 'agi_plus', 'agi'),
      'eva' => ausruestung_summe(teile, 'eva'),
      'hit' => 0
    }
  end

  # Element-Set einer Waffe/des Angriffs (XP: weapon.element_set).
  def self.waffen_elemente(defi, &nachschlagen)
    ausruestung(defi, &nachschlagen).flat_map do |teil|
      next [] unless waffe?(teil)
      Array(teil['element_set']).compact.map(&:to_s)
    end
  end

  # XP: Zustandsraten (atk_rate/pdef_rate/... in Prozent) werden über alle
  # aktiven Zustände multipliziert. 100 = unverändert.
  def self.mit_zustandsraten(wert, zustaende, feld)
    satz = 1.0
    Array(zustaende).compact.each do |zustand|
      next unless zustand.is_a?(Hash)
      rate = zustand["#{feld}_rate"]
      next if rate.nil?
      satz *= rate.to_i / 100.0
    end
    [(wert.to_f * satz).round, 0].max
  end

  # XP: plus_state_set / minus_state_set - ein Zustand zieht weitere Zustände
  # nach sich und hebt andere auf. Rückgabe: [hinzufügen, entfernen].
  def self.zustandsfolge(defi)
    return [[], []] unless defi.is_a?(Hash)
    [Array(defi['plus_state_set']).compact.map(&:to_s),
     Array(defi['minus_state_set']).compact.map(&:to_s)]
  end
end
