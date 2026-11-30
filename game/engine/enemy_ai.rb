#encoding: utf-8
# ============================================================================
#  enemy_ai.rb - Gegner-Aktionstabelle (Backend, Etappe A6).
#
#  XP: RPG::Enemy::Action mit kind/basic/skill_id/condition_type/
#  condition_param1/condition_param2/rating. Game_Enemy#make_action wählt
#  unter den erfüllten Aktionen die mit dem höchsten Rang und würfelt dann
#  gewichtet (XP behält Aktionen mit rating > max_rating - 3).
#
#  Die Datenbank darf die XP-Zahlen ODER sprechende Namen schreiben:
#    kind:      0/basic, 1/skill, 2/transform
#    basic:     0/attack, 1/guard, 2/escape, 3/nothing
#    condition: 0/always, 1/turn, 2/hp, 3/level, 4/switch
#
#  Reine Logik ohne Engine-Zustand - der Kontext wird hereingereicht.
# ============================================================================

module EnemyAI
  KINDS  = { 0 => 'basic', 1 => 'skill', 2 => 'transform' }.freeze
  BASICS = { 0 => 'attack', 1 => 'guard', 2 => 'escape', 3 => 'nothing' }.freeze
  CONDITIONS = { 0 => 'always', 1 => 'turn', 2 => 'hp', 3 => 'level',
                 4 => 'switch' }.freeze

  # XP: nur Aktionen nahe am besten Rang dürfen gezogen werden.
  RATING_FENSTER = 3

  def self.norm(wert, tabelle, default)
    return default if wert.nil?
    return tabelle[wert.to_i] || default if wert.is_a?(Numeric)
    text = wert.to_s.strip.downcase
    return text if tabelle.value?(text)
    return tabelle[text.to_i] if text.match?(/\A\d+\z/)
    default
  end

  def self.art(aktion) = norm(aktion['kind'], KINDS, 'basic')
  def self.basic(aktion) = norm(aktion['basic'], BASICS, 'attack')
  def self.bedingung(aktion) = norm(aktion['condition'] || action_typ(aktion), CONDITIONS, 'always')
  # XP-Default-Rang ist 5; geführt wird 1..10.
  def self.rating(aktion)
    wert = aktion['rating'].nil? ? 5 : aktion['rating'].to_i
    [[wert, 1].max, 10].min
  end

  # XP schreibt condition_type; die JSON-Form nutzt condition.
  def self.action_typ(aktion)
    aktion['condition_type']
  end

  def self.param(aktion, nummer)
    (aktion["param#{nummer}"] || aktion["condition_param#{nummer}"]).to_i
  end

  # Kontext: { turn:, hp_prozent:, level:, switch: ->(id){bool}, state: ->(id){bool} }
  # `turn` ist die laufende Rundennummer (0-basiert wie Battle.turn).
  def self.erfuellt?(aktion, kontext)
    return false unless aktion.is_a?(Hash)

    case bedingung(aktion)
    when 'always' then true
    when 'turn'
      # XP: Runde a, Wiederholung b -> (turn - a) % b == 0, ab Runde a.
      a = param(aktion, 1)
      b = [param(aktion, 2), 1].max
      runde = kontext[:turn].to_i
      runde >= a && ((runde - a) % b).zero?
    when 'hp'
      unten = param(aktion, 1)
      oben = param(aktion, 2)
      unten, oben = oben, unten if unten > oben
      prozent = kontext[:hp_prozent].to_i
      prozent >= unten && prozent <= oben
    when 'level'
      kontext[:level].to_i >= param(aktion, 1)
    when 'switch'
      pruefer = kontext[:switch]
      pruefer.respond_to?(:call) ? !!pruefer.call(param(aktion, 1)) : false
    when 'state'
      pruefer = kontext[:state]
      pruefer.respond_to?(:call) ? !!pruefer.call(param(aktion, 1)) : false
    else true
    end
  end

  def self.verfuegbare(aktionen, kontext)
    Array(aktionen).select { |a| a.is_a?(Hash) && erfuellt?(a, kontext) }
  end

  # XP: highest rating, dann gewichteter Wurf im Fenster (max - 3, max].
  # `wurf` (0.0..1.0) macht die Wahl deterministisch testbar.
  def self.waehle(aktionen, kontext, wurf: nil)
    liste = verfuegbare(aktionen, kontext)
    return nil if liste.empty?

    maximal = liste.map { |a| rating(a) }.max
    # Absteigend nach Rang: die bestbewertete Aktion liegt zuerst, die
    # gewichtete Wahl bleibt damit nachvollziehbar (XP würfelt gewichtet).
    eng = liste.select { |a| rating(a) > maximal - RATING_FENSTER }
               .sort_by { |a| -rating(a) }
    summe = eng.sum { |a| rating(a) }
    return eng.first if summe <= 0

    anteil = wurf.nil? ? rand : [[wurf.to_f, 0.0].max, 0.999999].min
    ziel = (anteil * summe).to_i
    durchlauf = 0
    eng.each do |a|
      durchlauf += rating(a)
      return a if ziel < durchlauf
    end
    eng.last
  end

  # Fertigkeit einer Aktion (XP: skill_id); JSON darf `skill` schreiben.
  def self.skill_id(aktion)
    (aktion['skill'] || aktion['skill_id']).to_s
  end

  # Zielrichtung einer Gegnerfertigkeit: XP-Ziele 0..3 (Gegner/Verbündete)
  # werden hier auf die Rune3D-Sicht gemappt - Gegner fertigen Helden an,
  # Heilung/Buff wirkt auf eigene Reihen.
  def self.auf_helden?(aktion, skill)
    return true if art(aktion) != 'skill'
    ziel = (skill.is_a?(Hash) ? skill['scope'] : nil).to_s
    !%w[ally self].include?(ziel)
  end
end
