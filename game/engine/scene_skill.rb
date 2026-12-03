#encoding: utf-8
# ============================================================================
#  Scene_Skill (A5, XP 048-051) - Fertigkeiten außerhalb des Kampfes.
#
#  Drei Ebenen wie in XP: Held wählen, Fertigkeit wählen, Ziel wählen.
#  XP erlaubt das über `occasion` (0 nie, 1 immer, 2 nur Menü, 3 nur Kampf).
#  Ohne Angabe gelten Heilung/Buffs als menüfähig, Schadenfertigkeiten nicht.
#  Die Wirkung läuft über Party (change_hp/change_state), damit Spielstand,
#  Anzeige und Event-Befehle dieselbe Wahrheit teilen.
# ============================================================================

class Scene_Skill < Scene_Selectable
  OCCASIONS = { 0 => 'never', 1 => 'always', 2 => 'menu', 3 => 'battle' }.freeze

  attr_reader :ebene, :held_index, :skill_index

  def initialize(rueckkehr: nil)
    super
    @ebene = :held
    @held_index = 0
    @skill_index = 0
  end

  def titel = 'Fertigkeiten'

  def helden
    defined?(Party) ? Party.actors : []
  end

  def held
    helden[@ebene == :held ? @index : @held_index]
  end

  # XP: occasion entscheidet, ob eine Fertigkeit im Menü nutzbar ist.
  def self.menue_faehig?(skill)
    return false unless skill.is_a?(Hash)

    wert = skill['occasion']
    if wert.nil?
      return %w[heal buff].include?(skill['kind'].to_s)
    end
    art = if wert.is_a?(Numeric)
            OCCASIONS[wert.to_i] || 'never'
          else
            wert.to_s.strip.downcase
          end
    %w[always menu].include?(art)
  end

  def skills_fuer(held)
    return [] if held.nil?

    Party.skills(held).filter_map do |id|
      skill = Party.skill_def(id)
      skill if self.class.menue_faehig?(skill)
    end
  end

  def liste
    case @ebene
    when :held then helden
    when :skill then skills_fuer(held)
    else helden
    end
  end

  def listen_texte
    case @ebene
    when :held
      helden.map { |a| "#{a.name}  MP #{a.mp}/#{a.max_mp}" }
    when :skill
      skills_fuer(held).map { |s| "#{s['name'] || s['id']}  #{s['mp'].to_i} MP" }
    else
      helden.map { |a| "#{a.name}  HP #{a.hp}/#{a.max_hp}" }
    end
  end

  def bestaetigen
    case @ebene
    when :held
      if held.nil?
        @meldung = 'Keine Helden in der Party'
        return ablehnen
      end
      @held_index = @index
      if skills_fuer(held).empty?
        @meldung = "#{held.name} kann hier keine Fertigkeit wirken"
        return ablehnen
      end
      @ebene = :skill
      @index = 0
      @meldung = nil
      klick
    when :skill
      skill = skills_fuer(held)[@index]
      return ablehnen if skill.nil?

      if skill_cost(skill) > held.mp
        @meldung = 'Nicht genug MP'
        return ablehnen
      end
      @skill_index = @index
      if zielwahl_noetig?(skill)
        @ebene = :ziel
        @index = @held_index
        @meldung = nil
        klick
      else
        wirken(skill, held)
      end
    else
      skill = skills_fuer(held)[@skill_index]
      wirken(skill, gewaehltes_ziel) if skill
    end
  end

  def skill_cost(skill)
    [(skill['mp'] || 0).to_i, 0].max
  end

  def zielwahl_noetig?(skill)
    skill['kind'].to_s == 'heal' || skill_scope(skill) == 'ally'
  end

  def skill_scope(skill)
    art = (skill['scope'] || 'enemy').to_s
    %w[ally self].include?(art) ? art : 'enemy'
  end

  def gewaehltes_ziel
    helden[@index]
  end

  # Wirkung im Menü: MP abbuchen, dann Heilung oder Zustand. Schaden wirkt
  # außerhalb des Kampfes nicht (XP: kein Ziel vorhanden).
  def wirken(skill, ziel)
    return if skill.nil? || ziel.nil?

    anwender = held
    kosten = skill_cost(skill)
    if anwender.nil? || anwender.mp < kosten
      @meldung = 'Nicht genug MP'
      return ablehnen
    end
    name = skill['name'] || skill['id']
    case skill['kind'].to_s
    when 'heal'
      if ziel.hp >= ziel.max_hp && ziel.hp.positive?
        @meldung = "#{ziel.name} ist bereits voll geheilt"
        return ablehnen
      end
      anwender.mp -= kosten
      betrag = [(skill['power'] || 20).to_i + (anwender.spi.to_i / 2.0).round, 1].max
      vorher = ziel.hp
      Party.change_hp(ziel.id, betrag)
      @meldung = "#{name}: #{ziel.name} +#{ziel.hp - vorher} HP"
    when 'buff'
      zustand = skill['state'].to_s
      if zustand.empty? || Party.state_def(zustand).nil?
        @meldung = "#{name} hat kein Ziel"
        return ablehnen
      end
      anwender.mp -= kosten
      Party.change_state(ziel.id, zustand, mode: 'add', turns: skill['turns'])
      @meldung = "#{name}: #{ziel.name}"
    else
      @meldung = "#{name} ist nur im Kampf nutzbar"
      return ablehnen
    end
    klick(0.7)
    @ebene = :skill
    @index = @skill_index
    cursor_klemmen!
  end

  def zurueck
    case @ebene
    when :ziel
      @ebene = :skill
      @index = @skill_index
      @meldung = nil
      klick
    when :skill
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
