#encoding: utf-8
# ============================================================================
#  XPCommandBridge (ROADMAP A8 / Schritt B-2): die dünne Brücke zwischen den
#  JSON-Befehlen der Engine ({"cmd":"switch",...}) und der echten RGSS-
#  Befehlsausführung XP::Interpreter (063-069, RPG::EventCommand-Listen).
#
#  Zwei Aufgaben:
#    1. Übersetzung JSON -> RPG::EventCommand (code/indent/parameters), auch
#       verschachtelte Zweige/Schleifen als flache RGSS-Liste mit Einzug.
#    2. Ausführung über XP::Interpreter (run / execute).
#
#  Namen vs. IDs: Rune3D führt Schalter/Variablen beim NAMEN (GameState),
#  RGSS beim Integer-Index. Die Brücke vergibt stabile IDs (Registry) und die
#  S2-Wrapper ($game_switches/$game_variables) lösen registrierte IDs wieder
#  auf den Namen auf - so treffen die XP-Befehle den namensbasierten Zustand.
#  Items/Waffen/Rüstungen nutzen die A1-Brücke RGSS.data_id/data_key.
#
#  Kopflos testbar: ruby -I game/engine tools/xp_interpreter_test.rb
# ============================================================================

module XPCommandBridge
  # Registry: Name <-> stabile Integer-ID für Schalter/Variablen. IDs starten
  # hoch (1000+), damit sie nicht mit nativen RGSS-Indizes kollidieren.
  @switch_ids = {}
  @switch_names = {}
  @variable_ids = {}
  @variable_names = {}
  @next_id = 1000

  module_function

  # ------------------------------------------------------------- Registry
  def switch_id(name)
    key = name.to_s
    @switch_ids[key] ||= neue_id(@switch_names, key)
  end

  def switch_name(id) = @switch_names[id]

  def variable_id(name)
    key = name.to_s
    @variable_ids[key] ||= neue_id(@variable_names, key)
  end

  def variable_name(id) = @variable_names[id]

  def neue_id(names, key)
    id = (@next_id += 1)
    names[id] = key
    id
  end

  # Registry zurücksetzen (Tests/Neustart).
  def reset!
    @switch_ids = {}
    @switch_names = {}
    @variable_ids = {}
    @variable_names = {}
    @next_id = 1000
  end

  # ------------------------------------------------------- Einzelbefehl
  # Übersetzt einen JSON-Befehl in ein RPG::EventCommand (oder nil, wenn der
  # Befehl nicht über die RGSS-Brücke läuft - dann bleibt die Engine zuständig).
  def command(cmd)
    return nil unless cmd.is_a?(Hash)

    case cmd['cmd'].to_s
    when 'switch'
      id = switch_id(cmd['name'])
      ec(121, [id, id, cmd['value'] ? 0 : 1])
    when 'toggle_switch'
      id = switch_id(cmd['name'])
      aktuell = GameState.switch(cmd['name'].to_s)
      ec(121, [id, id, aktuell ? 1 : 0])
    when 'variable'         then variable_command(cmd)
    when 'self_switch'      then self_switch_command(cmd)
    when 'gold'             then gold_command(cmd)
    when 'item'             then item_command(cmd, 126, :items)
    when 'weapon'           then item_command(cmd, 127, :weapons)
    when 'armor'            then item_command(cmd, 128, :armors)
    when 'party_member'     then party_command(cmd)
    when 'timer'            then timer_command(cmd)
    when 'wait'             then ec(106, [((cmd['seconds'] || 0).to_f * 40).round])
    when 'common_event'     then common_event_command(cmd)
    when 'set_event_location', 'move_player' then location_command(cmd)
    when 'conditional_branch' then branch_command(cmd, 0)
    when 'exit_event'       then ec(115)
    when 'erase_event'      then ec(116)
    end
  end

  # A7: Diese Operanden-Quellen liest die Engine live (Operands). XP kennt
  # die Rune3D-Zustände nicht: $game_actors/$game_troop sind nicht das
  # Backend, und ein fehlender Gegner ist in XP der Wert 0 - Rune3D lässt
  # die Variable dann unverändert. Die Listen-Übersetzung (to_rgss) bleibt
  # vollständig, damit ein Export nach RGSS alle Quellen mitnimmt.
  ENGINE_QUELLEN = %w[self actor enemy character other].freeze

  def engine_operand?(cmd)
    return false unless cmd.is_a?(Hash) && cmd['cmd'].to_s == 'variable'

    ENGINE_QUELLEN.include?(cmd['source'].to_s.strip.downcase)
  end

  # Führt einen einzelnen JSON-Befehl über XP::Interpreter aus. nil, wenn der
  # Befehl nicht über die Brücke läuft (Engine bleibt zuständig).
  def execute(cmd)
    return nil if engine_operand?(cmd)
    return nil if xp_blockiert?

    rgss = command(cmd)
    return nil unless rgss
    return nil unless interpreter_ready?

    it = XP::Interpreter.new
    it.setup([rgss, ec(0)], 0)
    it.update
    it
  end

  # A7-Fix: XP::Interpreter#update bricht sofort ab, wenn ein Szenen-Flag
  # steht (Kampf/Menü/Laden/Name/Game Over) oder eine Aktion erzwungen wird.
  # Dann wurde NICHTS ausgeführt - früher galt der leere Lauf trotzdem als
  # Erfolg und der Befehl war verloren. nil lässt die Engine ihn ausführen.
  def xp_blockiert?
    return false unless defined?($game_temp) && $game_temp

    t = $game_temp
    !!(t.battle_calling || t.shop_calling || t.name_calling || t.menu_calling ||
       t.save_calling || t.gameover || t.forcing_battler)
  end

  def interpreter_ready?
    defined?(XP) && XP.const_defined?(:Interpreter) && XPBoot.interpreter_loaded?
  end

  # ------------------------------------------------------- Listen-Übersetzung
  # Übersetzt eine JSON-Befehlsliste (mit then/else/commands/branches) in eine
  # flache RGSS-Liste mit Einzug und Verzweigungs-Codes. Endet mit Code 0.
  def to_rgss(liste, indent = 0)
    out = []
    Array(liste).each do |cmd|
      next unless cmd.is_a?(Hash)

      case cmd['cmd'].to_s
      when 'if_switch', 'if_variable', 'if_gold', 'if_item', 'if_script', 'if_self_switch'
        out << conditional_command(cmd, indent)
        out.concat(to_rgss(cmd['then'] || [], indent + 1))
        out << ec(411, [], indent)                       # Else
        out.concat(to_rgss(cmd['else'] || [], indent + 1))
        out << ec(412, [], indent)                       # End
      when 'conditional_branch'
        # A7: die 13 Arten laufen über denselben Zweig-Vertrag wie if_*.
        rgss = branch_command(cmd, indent)
        next unless rgss

        out << rgss
        out.concat(to_rgss(cmd['then'] || [], indent + 1))
        out << ec(411, [], indent)
        out.concat(to_rgss(cmd['else'] || [], indent + 1))
        out << ec(412, [], indent)
      when 'loop'
        out << ec(112, [], indent)
        out.concat(to_rgss(cmd['commands'] || [], indent + 1))
        out << ec(413, [], indent)                       # Repeat Above
      when 'break'
        out << ec(113, [], indent)
      when 'label'
        out << ec(118, [cmd['name'].to_s], indent)
      when 'jump'
        out << ec(119, [cmd['name'].to_s], indent)
      else
        rgss = command(cmd)
        if rgss
          rgss.indent = indent   # Einzug der aktuellen Ebene setzen
          out << rgss
        end
      end
    end
    out << ec(0, [], indent) if indent.zero?
    out
  end

  # Führt eine JSON-Liste vollständig über XP::Interpreter aus (blockierende
  # Befehle wie Text bleiben außen vor - die Engine koordiniert das Fenster).
  def run(liste, event_id: 0)
    return nil unless interpreter_ready?

    it = XP::Interpreter.new
    it.setup(to_rgss(liste), event_id)
    500.times { it.update; break unless it.running? }
    it
  end

  # ------------------------------------------------------- Befehls-Details
  def ec(code, parameters = [], indent = 0)
    RPG::EventCommand.new(code, indent, parameters)
  end

  # variable: {name, value|add|op}. XP 122: [start, end, op, operandtyp, operand].
  # A7: alle Quellen ausser "self" (Rune3D-Zusatz) haben ein XP-Gegenstück;
  # die Engine bleibt für "self" und für unübersetzbare Angaben zuständig.
  QUELLEN_TYP = { 'const' => 0, 'constant' => 0, 'variable' => 1, 'random' => 2,
                  'item' => 3, 'actor' => 4, 'enemy' => 5, 'character' => 6,
                  'other' => 7 }.freeze
  # XP-Parametertabellen aus "066 - Interpreter 4" (Reihenfolge ist Vertrag).
  XP_HELD_PARAM = %w[level exp hp sp maxhp maxsp str dex agi int atk pdef mdef eva].freeze
  XP_GEGNER_PARAM = %w[hp sp maxhp maxsp str dex agi int atk pdef mdef eva].freeze
  XP_FIGUR_PARAM = %w[x y direction screen_x screen_y terrain_id].freeze
  XP_ZAEHLER_PARAM = %w[map_id party_size gold steps play_time timer save_count].freeze
  # XP 111: Bedingungsart -> Parameterindex (065 - Interpreter 3).
  XP_ART = { 'switch' => 0, 'variable' => 1, 'self_switch' => 2, 'timer' => 3,
             'actor' => 4, 'enemy' => 5, 'character' => 6, 'gold' => 7, 'item' => 8,
             'weapon' => 9, 'armor' => 10, 'button' => 11, 'script' => 12 }.freeze

  def variable_command(cmd)
    quelle = cmd['source'].to_s.strip.downcase
    quelle = 'const' if quelle.empty?
    typ = QUELLEN_TYP[quelle]
    return nil if typ.nil?

    id = variable_id(cmd['name'])
    op, operand = variable_operand(cmd)
    parameter = [id, id, op, typ, operand]
    case typ
    when 1
      name = cmd['src'].to_s.strip
      return nil if name.empty?

      parameter[4] = variable_id(name)
    when 2
      # Engine: rand(obergrenze) = 0 .. obergrenze-1. XP: min + rand(max-min+1).
      grenze = (cmd['value'] || 0).to_i
      return nil if grenze < 1

      parameter[4] = 0
      parameter[5] = grenze - 1
    when 3
      name = cmd['src'].to_s.strip
      return nil if name.empty?

      parameter[4] = RGSS.data_id(:items, name) || 0
    when 4
      param = XP_HELD_PARAM.index(param_name(cmd))
      return nil if param.nil?

      parameter[4] = RGSS.data_id(:actors, cmd['src']) || 0
      parameter[5] = param
    when 5
      param = XP_GEGNER_PARAM.index(param_name(cmd))
      return nil if param.nil?

      parameter[4] = (cmd['enemy_slot'] || cmd['src'] || 0).to_i
      parameter[5] = param
    when 6
      param = XP_FIGUR_PARAM.index(param_name(cmd))
      figur = figur_parameter(cmd)
      return nil if param.nil? || figur.nil?

      parameter[4] = figur
      parameter[5] = param
    when 7
      param = XP_ZAEHLER_PARAM.index(param_name(cmd))
      return nil if param.nil?

      parameter[4] = param
    end
    ec(122, parameter)
  end

  # A7: der XP-Wertname einer Quelle (param, ersatzweise parameter).
  def param_name(cmd)
    name = (cmd['param'] || cmd['parameter']).to_s.strip.downcase
    { 'terrain' => 'terrain_id', 'maxmp' => 'maxsp', 'mp' => 'sp',
      'def' => 'pdef', 'spi' => 'int', 'intelligence' => 'int' }.fetch(name, name)
  end

  # A7: XP-Adresse einer Figur (-1 Spieler, 0 dieses Event, sonst Event-ID).
  # Ein Name lässt sich in RGSS nicht adressieren -> nil (Engine bleibt dran).
  def figur_parameter(cmd)
    ziel = (cmd['target'] || cmd['character'] || cmd['src'] || 'player').to_s.strip.downcase
    return -1 if ziel.empty? || %w[player spieler].include?(ziel)
    return 0 if %w[this_event event_this selbst 0].include?(ziel)
    return ziel.to_i if ziel.match?(/\A\d+\z/)

    nil
  end

  # XP 202: [figur, 0=direkt, x, y, richtung]. Ohne übersetzbare Figur oder
  # mit relativer Angabe bleibt die Engine zuständig.
  def location_command(cmd)
    return nil if cmd['relative']

    figur = figur_parameter(cmd)
    return nil if figur.nil?

    x = cmd['x']
    y = cmd.key?('y') ? cmd['y'] : cmd['z']
    return nil if x.nil? || y.nil?

    ec(202, [figur, 0, x.to_f, y.to_f, (cmd['direction'] || 0).to_i])
  end

  # A7: conditional_branch (XP 111) als RGSS-Parameter. Nur Arten mit einem
  # XP-Gegenstück und ohne Rune3D-Erweiterung werden übersetzt; sonst nil.
  def branch_command(cmd, indent = 0)
    art = cmd['kind'].to_s.strip.downcase
    typ = XP_ART[art]
    return nil if typ.nil?

    vergleich = vergleich_operator(cmd['comparator'] || cmd['op'] || '==')
    case art
    when 'switch'
      ec(111, [0, switch_id(cmd['switch_id'] || cmd['name']), cmd['value'] ? 0 : 1], indent)
    when 'variable'
      ec(111, [1, variable_id(cmd['variable_id'] || cmd['name']), 0,
               (cmd['value'] || 0).to_f, vergleich], indent)
    when 'self_switch'
      ec(111, [2, (cmd['letter'] || 'A').to_s, cmd['value'] ? 0 : 1], indent)
    when 'timer'
      ec(111, [3, (cmd['seconds'] || 0).to_f, %w[<= <].include?(cmd['comparator'].to_s) ? 1 : 0], indent)
    when 'actor'
      ec(111, [4, RGSS.data_id(:actors, cmd['actor_id'] || cmd['name']) || 0, 0], indent)
    when 'enemy'
      ec(111, [5, (cmd['enemy_slot'] || 0).to_i, 0], indent)
    when 'character'
      # XP kennt nur die Blickrichtung; andere Figurwerte bleiben Engine-Sache.
      return nil unless param_name(cmd) == 'direction'

      figur = figur_parameter(cmd)
      return nil if figur.nil? || !%w[== !=].include?((cmd['comparator'] || '==').to_s)
      return nil if (cmd['comparator'] || '==').to_s == '!='

      ec(111, [6, figur, (cmd['value'] || 2).to_i], indent)
    when 'gold'
      ec(111, [7, (cmd['value'] || 0).to_f, gold_operator(cmd['comparator'])], indent)
    when 'item'
      ec(111, [8, RGSS.data_id(:items, cmd['item_id'] || cmd['name']) || 0], indent)
    when 'weapon'
      ec(111, [9, RGSS.data_id(:weapons, cmd['weapon_id']) || 0], indent)
    when 'armor'
      ec(111, [10, RGSS.data_id(:armors, cmd['armor_id']) || 0], indent)
    when 'button'
      ec(111, [11, (cmd['button'] || 0).to_i], indent)
    when 'script'
      code = (cmd['expression'] || cmd['code']).to_s
      return nil if code.empty?

      ec(111, [12, code], indent)
    end
  end

  def variable_operand(cmd)
    if cmd.key?('op')
      op = { 'set' => 0, 'add' => 1, 'sub' => 2, 'mul' => 3, 'div' => 4, 'mod' => 5 }
             .fetch(cmd['op'].to_s, 0)
      [op, operand_wert(cmd)]
    elsif cmd.key?('add')
      [1, cmd['add'].to_f]
    else
      [0, cmd['value'].to_f]
    end
  end

  def operand_wert(cmd)
    (cmd['value'] || cmd['operand'] || 0).to_f
  end

  # self_switch: {letter, value}. XP 123: [letter, 0=ON/1=OFF]. Das Event wird
  # über den Interpreter-Owner bestimmt; hier für das aktuelle Event (id 0).
  def self_switch_command(cmd)
    ec(123, [cmd['letter'].to_s, cmd['value'] ? 0 : 1])
  end

  # gold: {amount} (negativ = abziehen). XP 125: [0=+/1=-, operandtyp, operand].
  def gold_command(cmd)
    amount = (cmd['amount'] || 0).to_f
    ec(125, [amount.negative? ? 1 : 0, 0, amount.abs])
  end

  # item/weapon/armor: {name, count|take}. XP 126/127/128:
  # [id, 0=+/1=-, operandtyp, operand]. Name -> A1-Index. Leerer Name bleibt
  # Engine-Sache (Warnung), damit die Brücke kein Item 0 vergibt.
  def item_command(cmd, code, sammlung)
    return nil if cmd['name'].to_s.empty?

    id = RGSS.data_id(sammlung, cmd['name']) || 0
    if cmd.key?('take')
      ec(code, [id, 1, 0, cmd['take'].to_i])
    else
      ec(code, [id, 0, 0, (cmd['count'] || 1).to_i])
    end
  end

  # party_member: {name, mode add|remove}. XP 129: [actor_id, 0=add/1=remove].
  def party_command(cmd)
    id = RGSS.data_id(:actors, cmd['name']) || 0
    ec(129, [id, cmd['mode'].to_s == 'remove' ? 1 : 0])
  end

  # timer: {mode start|stop, seconds}. XP 124: [0=start/1=stop, seconds].
  def timer_command(cmd)
    if cmd['mode'].to_s == 'stop'
      ec(124, [1, 0])
    else
      ec(124, [0, (cmd['seconds'] || 0).to_i])
    end
  end

  # common_event: {name}. XP 117: [common_event_id]. Name -> A1-Index.
  def common_event_command(cmd)
    id = RGSS.data_id(:common_events, cmd['name']) || 0
    ec(117, [id])
  end

  # Bedingte Verzweigung (XP 111). RGSS-Parameterformate (aus 065):
  #   0 Schalter  [0, id, 0=ON/1=OFF]
  #   1 Variable  [1, id, 0=konst/1=var, operand, operator]
  #   2 Self-Sw.  [2, buchstabe, 0=ON/1=OFF]
  #   7 Gold      [7, betrag, 0=mehr(>=)/1=weniger(<=)]
  #   8 Item      [8, id]   (Besitz > 0)
  #   12 Skript   [12, code]
  def conditional_command(cmd, indent)
    case cmd['cmd'].to_s
    when 'if_switch'
      id = switch_id(cmd['name'])
      ec(111, [0, id, cmd['value'] ? 0 : 1], indent)
    when 'if_variable'
      id = variable_id(cmd['name'])
      ec(111, [1, id, 0, cmd['value'].to_f, vergleich_operator(cmd['op'])], indent)
    when 'if_gold'
      ec(111, [7, (cmd['value'] || 0).to_f, gold_operator(cmd['op'])], indent)
    when 'if_item'
      id = RGSS.data_id(:items, cmd['name']) || 0
      ec(111, [8, id], indent)
    when 'if_script'
      ec(111, [12, cmd['code'].to_s], indent)
    when 'if_self_switch'
      ec(111, [2, cmd['letter'].to_s, cmd['value'] ? 0 : 1], indent)
    else
      ec(111, [12, 'false'], indent)
    end
  end

  # XP 111 Variablen-Vergleichsoperator (0==, 1>=, 2<=, 3>, 4<, 5!=).
  def vergleich_operator(op)
    { '==' => 0, '>=' => 1, '<=' => 2, '>' => 3, '<' => 4, '!=' => 5 }.fetch(op.to_s, 0)
  end

  # XP 111 Gold-Vergleich (0=mehr/gleich, 1=weniger/gleich).
  def gold_operator(op)
    %w[<= <].include?(op.to_s) ? 1 : 0
  end
end