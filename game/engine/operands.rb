#encoding: utf-8
# ============================================================================
#  operands.rb - Werte aus dem Spiel als Operand (XP 122, A7).
#
#  XP liest eine Variable nicht nur aus einer Konstante: auch ein Heldenwert,
#  ein Gegnerwert, eine Figur auf der Karte oder ein Spielzähler dürfen die
#  Quelle sein. Diese Schicht übersetzt die XP-Parameternamen einmal für alle
#  Aufrufer (Legacy-Interpreter und typisierte Rpg-Schicht).
#
#  Rückgabe ist immer eine Zahl oder nil (= Parameter/Figur unbekannt). Der
#  Aufrufer entscheidet, ob er warnt; hier wird nichts geloggt.
#
#  Kopflos testbar: ruby -I game/engine tools/operands_test.rb
# ============================================================================

module Operands
  # XP-Parameternamen der Helden- und Gegnerwerte, klein geschrieben.
  HELDEN_FELDER = {
    'level' => :level, 'hp' => :hp, 'sp' => :mp, 'mp' => :mp,
    'exp' => :exp, 'maxhp' => :max_hp, 'maxsp' => :max_mp, 'maxmp' => :max_mp
  }.freeze
  GEGNER_FELDER = {
    'hp' => :hp, 'sp' => :mp, 'mp' => :mp,
    'maxhp' => :max_hp, 'maxsp' => :max_mp, 'maxmp' => :max_mp
  }.freeze
  # Werte, die Combat aus Ausrüstung und Grundwerten rechnet.
  KAMPF_FELDER = %w[str dex agi int atk pdef mdef eva hit].freeze
  # XP-Alternativnamen (Editor schreibt str/dex/int, Rune3D atk/agi/spi).
  KAMPF_ALIAS = { 'def' => 'pdef', 'spi' => 'int', 'intelligence' => 'int',
                  'strength' => 'str', 'dexterity' => 'dex', 'agility' => 'agi',
                  'attack' => 'atk', 'p_def' => 'pdef', 'm_def' => 'mdef' }.freeze

  module_function

  def parameter_name(wert)
    key = wert.to_s.strip.downcase
    KAMPF_ALIAS.fetch(key, key)
  end

  # Ein Wert eines Helden (Party::Actor oder Hash aus der Datenbank).
  def held_wert(held, parameter)
    return nil if held.nil?

    key = parameter_name(parameter)
    feld = HELDEN_FELDER[key]
    return lies(held, feld).to_f if feld
    return kampfwert(held, key) if KAMPF_FELDER.include?(key)

    nil
  end

  # Ein Wert eines Kampfgegners (Battle::Battler oder Hash).
  def gegner_wert(gegner, parameter)
    return nil if gegner.nil?

    key = parameter_name(parameter)
    feld = GEGNER_FELDER[key]
    return lies(gegner, feld).to_f if feld
    return kampfwert(gegner, key) if KAMPF_FELDER.include?(key)
    # Gegner haben keine Stufe/EXP; XP fragt sie nicht ab.
    nil
  end

  def lies(objekt, feld)
    return objekt[feld.to_s] || objekt[feld] if objekt.is_a?(Hash)
    return objekt.public_send(feld) if objekt.respond_to?(feld)

    0
  end

  # Kampfwerte: im Kampf liefert der Kämpfer sie selbst (Zustände wirken),
  # außerhalb rechnet Combat sie aus Datenbankwerten und Ausrüstung.
  def kampfwert(objekt, key)
    # Ein lebender Kämpfer kennt seine Werte selbst (Zustände/Ausrüstung sind
    # eingerechnet); ein Datenbank-Held wird über Combat nachgerechnet.
    if objekt.respond_to?(:state_bonus) && objekt.respond_to?(key)
      return objekt.public_send(key).to_f
    end
    return nil unless defined?(Combat) && Combat.respond_to?(:parameter)

    werte = Combat.parameter(hash_von(objekt)) { |kind, id| Party.equipment_def(kind, id) }
    werte[key].nil? ? nil : werte[key].to_f
  end

  # Combat liest String-Schlüssel; Party::Actor liefert Symbole. Darum wird
  # die oberste Ebene vereinheitlicht, ohne die Werte anzufassen.
  def hash_von(objekt)
    roh = if objekt.is_a?(Hash) then objekt
          elsif objekt.respond_to?(:defi_hash) then objekt.defi_hash
          elsif objekt.respond_to?(:to_h) then objekt.to_h
          else {}
          end
    roh.each_with_object({}) { |(k, v), h| h[k.to_s] = v }
  end

  # XP 122 "Character": Position/Richtung einer Figur (siehe Characters).
  def figur_wert(figur, parameter)
    return nil unless defined?(Characters)

    Characters.wert(figur, parameter)
  end

  # XP 122 "Other": Spielzähler. Unbekannte Zähler geben nil.
  def anderer_wert(parameter)
    case parameter_name(parameter)
    when 'map_id', 'map' then defined?(Game) && Game.respond_to?(:map_id) ? Game.map_id.to_f : 0.0
    when 'party_size', 'party' then defined?(Party) ? Party.actors.size.to_f : 0.0
    when 'gold' then defined?(Party) ? Party.gold.to_f : 0.0
    when 'steps' then defined?(Party) ? Party.steps.to_f : 0.0
    when 'timer' then $game_system.respond_to?(:timer_seconds) ? $game_system.timer_seconds.to_f : 0.0
    when 'save_count' then defined?(GameState) && GameState.respond_to?(:save_count) ? GameState.save_count.to_f : 0.0
    end
  end
end
