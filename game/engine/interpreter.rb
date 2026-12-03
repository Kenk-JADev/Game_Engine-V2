#encoding: utf-8
# ============================================================================
#  Event-Interpreter (angelehnt an RPG-Maker, aber schlank).
#
#  Kombi-Fenster (Z8, RPG-Maker-XP): Text, Wahl und Zahleneingabe teilen sich
#  EIN Fenster. Ein text-Kommando setzt die sichtbaren Zeilen; die Wahl
#  erscheint darunter im selben Fenster (früher: zweites Fenster). Das Fenster
#  bleibt offen, solange der Nachrichtenblock läuft (text/choices/
#  input_number) und schließt beim ersten anderen Kommando - wie in XP.
#
#  Führt eine Kommandoliste aus. Einige Kommandos sind "blockierend":
#  text (wartet auf Bestätigung) und warte (wartet auf Zeit). Solange der
#  Interpreter läuft, zeigt die Engine das Textfenster und sperrt das
#  Aktivieren weiterer Events (nur ein Interpreter zur Zeit).
#
#  Unterstützte Kommandos (game/data/maps/*.json):
#    {"cmd":"text","lines":["...", "..."]}
#    {"cmd":"choices","options":["Ja","Nein"],"branches":[[...],[...]],
#     "cancel":"aus"|"verzweigung"|n,"cancel_branch":[...]}
#                               (18f; cancel/Abbruch-Zweig Z5, n = Optionsnummer 0-basiert)
#    {"cmd":"switch","name":"a","value":true|false}
#    {"cmd":"toggle_switch","name":"a"}                                    (18f)
#    {"cmd":"variable","name":"a","value":n}        | {"add":n}
#    {"cmd":"if_switch","name":"a","value":b,"then":[...],"else":[...]}
#    {"cmd":"if_variable","name":"a","op":">=","value":n,"then":[...],"else":[...]}
#    {"cmd":"wait","seconds":n}
#    {"cmd":"teleport","x":n,"z":n,"yaw":n}
#    {"cmd":"move_player","x":n,"z":n,"relative":true|false}               (18f)
#    {"cmd":"log","text":"..."}
#    {"cmd":"item","name":"heiltrank","count":n}     | {"take":n}
#    {"cmd":"gold","amount":n}                       (negativ = abziehen)
#    {"cmd":"heal","amount":n}                       (leer/0 = voll heilen)
#    {"cmd":"weather","name":"regen","intensity":n}  (kein/regen/schnee, Etappe 17h)
#    {"cmd":"self_switch","letter":"A","value":true}     (Self-Switch, Etappe 19d)
#    {"cmd":"if_self_switch","letter":"A","value":b,"then":[...],"else":[...]}  (19d)
#    {"cmd":"fade","direction":"aus","seconds":0.5}      (Bildschirmblende, 19d)
#    {"cmd":"move_route","target":"Wanderer","steps":["up","warte"],
#     "repeat":false,"wait":false,"speed":2.0}        (Bewegungsroute, 19g)
#    {"cmd":"input_number","name":"ziffern","digits":3,"initial":0,
#     "cancel":true}                            (Zahleneingabe, 19i)
#    {"cmd":"battle","name":"waldweg","can_escape":true,"can_lose":false}
#                                                       (Kampf, 19i)
#    {"cmd":"save_game","slot":1} / {"cmd":"load_game","slot":1}           (18f)
#    {"cmd":"loop","commands":[...]}                    (Schleife, 20c; XP 112/413)
#    {"cmd":"break"}                                    (Schleife verlassen, 20c)
#    {"cmd":"label","name":"marke"}                     (Sprungmarke, 20c)
#    {"cmd":"jump","name":"marke"}                      (Sprung, 20c; nur im Block)
#    {"cmd":"exit_event"}                               (Event beenden, 20c)
#    {"cmd":"erase_event"}                              (Event löschen, 20c; bis Kartenwechsel)
#    {"cmd":"button_input","name":"taste","keys":["e"]} (Tasteneingabe, 20c)
#    {"cmd":"text_options","position":"oben","frame":false,"transparent":true}
#                                                       (Fenster-Optionen, 20c)
#    {"cmd":"common_event","name":"zeit_ansage"}          (Gemeinsames Event, 20c; XP 117)
#    {"cmd":"if_gold","op":">=","value":100,"then":[...],"else":[...]}   (20d; XP 111)
#    {"cmd":"if_item","name":"heiltrank","op":">=","value":1,"then":[...],"else":[...]}
#    {"cmd":"if_script","code":"$game_party.gold > 100","then":[...],"else":[...]}
#    {"cmd":"save_access","allowed":false} / menu_access / encounter_access
#                                                       (20d; XP 134/135/136)
#    {"cmd":"timer","mode":"start","seconds":120}       (Timer, 20d; XP 124)
#    {"cmd":"shop","goods":[{"item":"heiltrank","price":20}]}   (Laden, 20e; XP 302)
#    {"cmd":"name_input","actor":"arik","max":8,"cancel":true}  (Name, 20e; XP 303)
#    {"cmd":"screen_tone","r":-34,"g":0,"b":68,"gray":0,"frames":60} (20f; XP 223)
#    {"cmd":"flash","color":"weiss","strength":255,"frames":20}       (20f; XP 224)
#    {"cmd":"shake","power":5,"speed":5,"frames":40}         (Wackeln, 20f; XP 225)
#    {"cmd":"show_picture","number":1,"name":"pictures/logo.png","x":320,"y":240}
#    {"cmd":"move_picture","number":1,"x":200,"frames":40}
#    {"cmd":"rotate_picture","number":1,"speed":5}
#    {"cmd":"tint_picture","number":1,"r":-60,"frames":20}
#    {"cmd":"erase_picture","number":1}                      (Bilder, 20f; XP 231-235)
#    {"cmd":"play_bgm","name":"bgm/dorf.wav","volume":100,"pitch":100}  (21; XP 241)
#    {"cmd":"fadeout_bgm","seconds":2}                   (BGM ausblenden, 21; XP 242)
#    {"cmd":"play_bgs","name":"bgs/regen.wav","volume":80}          (21; XP 245)
#    {"cmd":"fadeout_bgs","seconds":1}                   (BGS ausblenden, 21; XP 246)
#    {"cmd":"save_bgm"}                (Musik merken, 23; XP 243)
#    {"cmd":"resume_bgm"}              (Musik zurueckholen, 23; XP 244)
#    {"cmd":"memorize_audio"}          (Musik + Hintergrundklang merken, 23; XP 247)
#    {"cmd":"restore_audio"}           (beide zurueckholen, 23; XP 248)
#    {"cmd":"menu"}                                        (Menü öffnen, 20f; XP 351)
#    {"cmd":"if_battle_result","result":"sieg","then":[],"else":[]}   (20f; XP 601-603)
#    {"cmd":"if_actor","name":"arik","then":[],"else":[]}   (Wenn Actor, 20d)
#    {"cmd":"if_button","name":"e","then":[],"else":[]}     (Wenn Taste, 20d)
#    {"cmd":"actor_hp","target":"alle","amount":-20}    (Werte ändern, 20d)
#    {"cmd":"actor_sp"/"actor_exp"/"actor_level",...}   (XP 311/312/315/316)
#    {"cmd":"state","actor":"alle","name":"gift","mode":"add"}   (24; XP 313)
#    {"cmd":"actor_param","actor":"arik","param":"max_hp","amount":10} (24; XP 317)
#    {"cmd":"actor_name","actor":"arik","name":"Arik der Kühne"}   (24; XP 320)
#    {"cmd":"actor_skill","actor":"arik","name":"eisspeer","mode":"add"} (XP 318)
#    {"cmd":"script","name":"projekt_script"}  |  {"cmd":"script","code":"..."}
# ============================================================================

# A7: Figur-Adresse und Spielwerte als Operand. Tests laden den Interpreter
# einzeln (ohne boot.rb), darum hier selbst nachziehen - wie in main.rb.
require 'characters' unless defined?(Characters)
require 'operands' unless defined?(Operands)

class Interpreter
  # @message = Zeilen, die auf Bestätigung warten (Kompatibilitäts-Zugang für
  # Tests/Skripte); das Fenster zeichnet `visible_lines`.
  attr_reader :message, :choices

  # Kommandos, die das Nachrichtenfenster offen halten (XP-Nachrichtenblock).
  NACHRICHTEN_BEFEHLE = %w[text choices input_number].freeze

  def initialize
    @stack = []      # Rahmen {list:, index:}
    @message = nil   # Zeilen, die auf die Bestätigung warten (nil = frei)
    @lines = []      # sichtbare Zeilen im Nachrichtenfenster (Kombi-Fenster)
    @choices = nil   # Wahlmöglichkeiten {options:, branches:, sel:}
    @wait_left = 0.0
    @route_wait = nil  # Etappe 19g: move_route mit wait blockiert hier
    @num_input = nil   # Etappe 19i: Zahleneingabe blockiert hier
    @battle_wait = false   # Etappe 19i: battle blockiert bis Kampfende
    @button_input = nil    # Etappe 20c: Tasteneingabe blockiert hier
    @shop_wait = false     # Etappe 20e: Laden blockiert bis Shop.close
    @name_wait = false     # Etappe 20e: Namenseingabe blockiert bis NameInput.close
  end

  def running?
    !@stack.empty? || !@message.nil? || !@choices.nil? || @wait_left > 0.0 ||
      !@route_wait.nil? || !@num_input.nil? || @battle_wait || !@button_input.nil? ||
      @shop_wait || @name_wait
  end

  # Zahleneingabe (19i): UI-Status für Game.draw / UI.nummer_eingabe.
  attr_reader :num_input

  def busy_number?
    !@num_input.nil?
  end

  def busy_battle?
    @battle_wait
  end

  # Sichtbare Zeilen im Nachrichtenfenster - bleibt während einer Wahl
  # darunter stehen (Kombi-Fenster, Z8).
  def visible_lines
    @lines
  end

  # Fenster offen? (Zeilen sichtbar, auch wenn gerade die Wahl läuft)
  def busy_text?
    !@lines.empty?
  end

  # Wartet der Text auf Bestätigung? (nur dann blinkt der ▾-Zeiger)
  def text_waiting?
    !@message.nil?
  end

  def busy_choices?
    !@choices.nil?
  end

  # Aus einem Projekt-Script: Textfenster öffnen (blockiert wie 'text').
  def say(lines)
    @lines = Array(lines)
    @message = @lines
  end

  # Etappe 43: Wahlmöglichkeiten von außen öffnen (Rpg::EventCommands).
  # Läuft über dasselbe Fenster wie der Befehl 'choices'; die Zweige bleiben
  # leer, das Ergebnis liest der Aufrufer über choice_index.
  def choose(options, cancel: :aus)
    return false if running?

    liste = Array(options).map(&:to_s)
    return false if liste.empty?

    @choice_index = nil
    @choices = { options: liste, branches: [], sel: 0, cancel: cancel, cancel_branch: [] }
    true
  end

  # Gewählte Option der letzten Wahl (0-basiert), nil solange keine gewählt ist.
  def choice_index
    @choice_index
  end

  # Etappe 48: einen Zweig (then/else) auf den Stack legen. Genutzt vom
  # generischen conditional_branch und von der EventRuntime-Brücke.
  def push_branch(commands)
    @stack.push(list: Array(commands), index: 0)
  end

  # Etappe 48 (XP 210): auf das Ende aller Bewegungsrouten warten.
  def wait_for_move_completion
    return false unless defined?(Mover) && Mover.active?
    @route_wait = :all
    true
  end

  # Eigentümer des laufenden Events (für Animationen/Self-Switches).
  attr_reader :owner

  # Etappe 43: Zahleneingabe von außen öffnen. Die Eingabe läuft über
  # UI.nummer_eingabe wie beim Befehl 'input_number' und schreibt in die
  # genannte Variable.
  def number_input(variable:, digits: 4, initial: 0, cancel: true)
    return false if running?

    stellen = digits.to_i.clamp(1, 8)
    start = initial.to_i.clamp(0, (10**stellen) - 1)
    @num_input = { variable: variable.to_s, digits: stellen,
                   ziffern: start.digits(10).then { |d| Array.new(stellen) { |i| d[i] || 0 } }.reverse,
                   sel: 0, cancel: cancel }
    true
  end

  # Startet eine Kommandoliste. Wird bereits gesprochen, wird ignoriert.
  # owner: auslösendes Objekt (z. B. Event/NPC) für Effekt-Ursprung etc.
  # common: Name des gemeinsamen Events (Etappe 20c) - nur für Log/Tiefe.
  def start(commands, owner = nil, common: nil)
    return false if running?
    @owner = owner
    rahmen = { list: commands || [], index: 0 }
    rahmen[:common] = common if common
    @stack.push(rahmen)
    true
  end

  # Gemeinsamer Frame-Takt mit den XP-Szenen: Graphics.frame_count. Die Engine
  # fährt den Interpreter in Game.update VOR dem Main-Fiber, der XP-Aufruf
  # sieht dieselbe Nummer. Ohne Graphics (isolierte Tests) gibt es keine
  # gemeinsame Uhr - dann dreht jeder Aufruf mit einem Frame als Vorgabe.
  def frame_vermerken
    return unless defined?(Graphics) && Graphics.respond_to?(:frame_count)

    @xp_frame = Graphics.frame_count
  end

  def xp_frame_dt
    rate = defined?(Graphics) && Graphics.respond_to?(:frame_rate) ? Graphics.frame_rate.to_f : 40.0
    rate = 40.0 unless rate.positive?
    if defined?(Graphics) && Graphics.respond_to?(:frame_count)
      return nil if @xp_frame == Graphics.frame_count
    end
    1.0 / rate
  end

  # Einen Frame weiterdrehen. Rendert bei Bedarf das Nachrichtenfenster.
  #
  # S7: XP-Szenen rufen `map_interpreter.update` OHNE dt auf (ein Frame pro
  # Tick). Es ist derselbe Interpreter, den die Engine schon in Game.update
  # gefahren hat - darum ist der XP-Aufruf pro Frame idempotent: hat dieser
  # Frame ihn schon gedreht, passiert nichts. Aufrufe MIT dt (Engine, Tests)
  # bleiben unverändert und drehen immer.
  def update(dt = nil)
    if dt.nil?
      dt = xp_frame_dt
      return if dt.nil?
    end
    frame_vermerken

    if @message
      advance_text
      return
    end

    if @choices
      advance_choices
      return
    end

    if @wait_left > 0.0
      @wait_left -= dt
      return
    end

    # Etappe 19g: move_route mit "wait" - blockieren, bis der Mover fertig ist.
    if @route_wait
      if @route_wait == :all
        return if defined?(Mover) && Mover.active?
      else
        return if Mover.running?(@route_wait)
      end
      @route_wait = nil
    end

    # Etappe 19i: Zahleneingabe blockiert; Eingabe läuft über UI.nummer_eingabe.
    return if @num_input

    # Etappe 20c: Tasteneingabe (XP 105) blockiert, bis eine der Tasten kommt.
    # Gespeichert wird die 1-basierte Position in der Tastenliste (XP legt
    # seinen Tastencode ab; die Position ist im Event lesbarer - LOGIK D6).
    if @button_input
      taste = @button_input[:keys].index { |k| Rune::Input.pressed?(k.to_sym) }
      return if taste.nil?
      GameState.set_variable(@button_input[:variable], taste + 1)
      Rune::Log.info("Tasteneingabe: '#{@button_input[:keys][taste]}' -> " \
                     "#{@button_input[:variable]} = #{taste + 1}")
      @button_input = nil
    end

    # Etappe 19i: battle blockiert, bis Battle.active? endet.
    if @battle_wait
      return if defined?(Battle) && Battle.active?
      @battle_wait = false
    end

    # Etappe 20e: der Laden blockiert, bis das Fenster schließt (XP 302).
    # XP wartet auf das Ruf-Flag (shop_calling), nicht nur auf das offene
    # Fenster: zwischen Befehl und Szenenwechsel ist noch kein Fenster offen.
    if @shop_wait
      wartet = if defined?(XPDialogBridge) && XPDialogBridge.aktiv?
                 XPDialogBridge.shop_wartet?
               else
                 defined?(Shop) && Shop.active?
               end
      return if wartet
      @shop_wait = false
    end

    # Etappe 20e: Namenseingabe blockiert wie der Laden (XP 303).
    if @name_wait
      wartet = if defined?(XPDialogBridge) && XPDialogBridge.aktiv?
                 XPDialogBridge.name_wartet?
               else
                 defined?(NameInput) && NameInput.active?
               end
      return if wartet
      @name_wait = false
    end

    # Kommandos abarbeiten, bis eines blockiert oder die Liste leer ist.
    64.times do
      frame = @stack.last
      break unless frame
      if frame[:index] >= frame[:list].size
        if frame[:loop] && !frame[:list].empty?
          frame[:index] = 0        # Schleife: von vorn (XP 413)
        else
          Rune::Log.warn('Interpreter: leere Schleife beendet') if frame[:loop]
          @stack.pop
          break
        end
      end

      cmd = frame[:list][frame[:index]]
      frame[:index] += 1

      # Kombi-Fenster (Z8): Text/Wahl/Zahl halten das Fenster offen; jeder
      # andere Befehl schließt es wie in XP (der Block ist zu Ende).
      typ = cmd.is_a?(Hash) ? cmd['cmd'].to_s : ''
      @lines = [] unless NACHRICHTEN_BEFEHLE.include?(typ)

      case cmd['cmd']
      when 'text'
        @lines = Array(cmd['lines'])
        @message = @lines
        return
      when 'choices'
        # Wahlmöglichkeiten (RPG-Maker-Show-Choices): blockiert, bis der
        # Spieler wählt; dann läuft der passende Zweig weiter. cancel
        # (XP "When Cancel", Z5): aus (Default) = Esc ignoriert,
        # "verzweigung" = eigener Abbruch-Zweig, Zahl N = Esc wie Option N.
        opts = Array(cmd['options']).map(&:to_s)
        next if opts.empty?
        @choices = { options: opts, branches: Array(cmd['branches']), sel: 0,
                     cancel: cancel_modus(cmd['cancel'], opts.size),
                     cancel_branch: Array(cmd['cancel_branch']) }
        return
      when 'wait'      then @wait_left = (cmd['seconds'] || 0.0).to_f; return
      when 'switch'    then xp_ausfuehren(cmd) || GameState.set_switch(cmd['name'], !!cmd['value'])
      when 'toggle_switch' then xp_ausfuehren(cmd) || GameState.toggle_switch(cmd['name'])
      when 'self_switch'   then apply_self_switch(cmd)
      when 'if_self_switch'
        branch = self_switch_zutrifft?(cmd)
        @stack.push(list: branch ? (cmd['then'] || []) : (cmd['else'] || []), index: 0)
      when 'variable'  then xp_ausfuehren(cmd) || apply_variable(cmd)
      when 'if_switch'
        branch = GameState.switch(cmd['name']) == !!cmd['value']
        @stack.push(list: branch ? (cmd['then'] || []) : (cmd['else'] || []), index: 0)
      when 'if_variable'
        branch = compare_variable(cmd)
        @stack.push(list: branch ? (cmd['then'] || []) : (cmd['else'] || []), index: 0)
      when 'if_gold'   # Etappe 20d: Wenn Gold (XP 111, Quelle Gold)
        branch = compare_zahl(Party.gold, cmd['op'], (cmd['value'] || 0).to_f)
        @stack.push(list: branch ? (cmd['then'] || []) : (cmd['else'] || []), index: 0)
      when 'if_item'   # Etappe 20d: Wenn Item (XP 111, Quelle Item)
        branch = compare_zahl(Party.item_count(cmd['name']), cmd['op'], (cmd['value'] || 0).to_f)
        @stack.push(list: branch ? (cmd['then'] || []) : (cmd['else'] || []), index: 0)
      when 'if_actor'   # Etappe 20d: Wenn Actor im Team (XP 111, Quelle Actor)
        branch = actor_im_team?(cmd['name'])
        @stack.push(list: branch ? (cmd['then'] || []) : (cmd['else'] || []), index: 0)
      when 'if_button'  # Etappe 20d: Wenn Taste gedrückt (XP 111, Quelle Button)
        branch = taste_gedrueckt?(cmd['name'])
        @stack.push(list: branch ? (cmd['then'] || []) : (cmd['else'] || []), index: 0)
      when 'if_battle_result'  # Etappe 20f (XP 601-603): Ergebnis des letzten
                               # Kampfs (Battle.result: :sieg/:flucht/:niederlage).
        ergebnis = defined?(Battle) && Battle ? Battle.result : nil
        branch = !cmd['result'].to_s.empty? && ergebnis.to_s == cmd['result'].to_s
        @stack.push(list: branch ? (cmd['then'] || []) : (cmd['else'] || []), index: 0)
      when 'if_script' # Etappe 20d: Wenn Script (XP 111, Quelle Script)
        @stack.push(list: script_zutreffend?(cmd) ? (cmd['then'] || []) : (cmd['else'] || []),
                    index: 0)
      when 'save_access'  # Etappe 20d: Speichern erlauben/sperren (XP 134)
        zugriff_setzen(cmd, :save_disabled)
      when 'menu_access'  # Etappe 20d: Menü erlauben/sperren (XP 135)
        zugriff_setzen(cmd, :menu_disabled)
      when 'encounter_access'  # Etappe 20d: Zufallskämpfe erlauben/sperren (XP 136)
        zugriff_setzen(cmd, :encounter_disabled)
      when 'timer'  # Etappe 20d: Timer steuern (XP 124)
        timer_steuern(cmd)
      when 'play_bgm'     # Etappe 21: Musik starten (XP 241)
        ton_abspielen(cmd, :bgm)
      when 'fadeout_bgm'  # Etappe 21: Musik ausblenden (XP 242)
        ton_ausblenden(cmd, :bgm)
      when 'play_bgs'     # Etappe 21: Hintergrundklang starten (XP 245)
        ton_abspielen(cmd, :bgs)
      when 'fadeout_bgs'  # Etappe 21: Hintergrundklang ausblenden (XP 246)
        ton_ausblenden(cmd, :bgs)
      when 'save_bgm'        # Etappe 23: Musik merken (XP 243)
        ton_merker(cmd)
      when 'resume_bgm'      # Etappe 23: Musik zurueckholen (XP 244)
        ton_merker(cmd)
      when 'memorize_audio'  # Etappe 23: Musik + Hintergrundklang merken (XP 247)
        ton_merker(cmd)
      when 'restore_audio'   # Etappe 23: beide zurueckholen (XP 248)
        ton_merker(cmd)
      when 'teleport'
        Rune::Player.teleport(cmd['x'].to_f, Game.gy(cmd['x'].to_f, cmd['z'].to_f) + 0.2,
                              cmd['z'].to_f)
        Game.reset_step_tracking if Game.respond_to?(:reset_step_tracking)
        Rune::Camera.yaw = (cmd['yaw'] || Math::PI).to_f
      when 'move_player'
        # Spieler bewegen (18f): absolut oder relativ zur aktuellen Position.
        # XP 202 pflegt zusätzlich target/event_id/y - siehe figur_versetzen.
        figur_versetzen(cmd)
      when 'set_event_location'
        # XP 202: eine Figur (Spieler, dieses Event, benanntes Event) versetzen.
        # Gleiche Wirkung wie move_player mit target, eigener Register-Typ.
        figur_versetzen(cmd)
      when 'save_game'
        Game.save_game((cmd['slot'] || 1).to_i)
      when 'load_game'
        # Achtung: Lädt die Karte neu und ersetzt damit auch diesen
        # Interpreter (Game.enter_map baut @interpreter neu). Befehle
        # nach load_game in derselben Liste laufen nicht mehr weiter.
        Game.load_game((cmd['slot'] || 1).to_i)
        return
      when 'log'
        Rune::Log.info("[Event] #{cmd['text']}")
      when 'script'
        code = cmd['code'].to_s
        if code.empty?
          Scripts.run(cmd['name'], self, @owner)
        else
          Scripts.run_code(cmd['name'] || 'inline', code, self, @owner)
        end
        return if @message
      when 'sound'
        Rune::Sound.play(cmd['name'].to_s, (cmd['volume'] || 1.0).to_f)
      when 'effect'
        # Ursprung: Event-Position (wenn vorhanden), sonst der Spieler.
        if @owner.respond_to?(:x) && @owner.respond_to?(:z)
          ox = @owner.x.to_f
          oz = @owner.z.to_f
          oy = Game.gy(ox, oz) + (cmd['height'] || 1.0).to_f
        else
          px, py, pz = Rune::Player.position
          ox, oy, oz = px, py + 1.0, pz
        end
        case cmd['name'].to_s
        when 'sparkle' then Effects.sparkle(ox, oy, oz)
        when 'dust'    then Effects.dust(ox, oy, oz)
        else Effects.burst(ox, oy, oz, color: (cmd['color'] || 0xFFD866))
        end
        Rune::Log.info("[Event] Effekt: #{cmd['name']} (#{Effects.count} Partikel)")
        Rune::Log.info("[Event] Sound: #{cmd['name']}")
      when 'item'   # {"cmd":"item","name":"heiltrank","count":2} / {"take":1}
        unless xp_ausfuehren(cmd)
          key = cmd['name'].to_s
          if key.empty?
            Rune::Log.warn("Interpreter: item ohne name")
          elsif cmd.key?('take')
            Party.take_item(key, cmd['take'].to_i)
          else
            Party.add_item(key, (cmd['count'] || 1).to_i)
          end
        end
      when 'gold'   # {"cmd":"gold","amount":50}  (negativ = abziehen)
        xp_ausfuehren(cmd) || Party.add_gold(cmd['amount'].to_i)
      when 'actor_hp'  # XP 311: HP ändern, Operand konstant oder aus Variable
        wert = actor_wert_operand(cmd)
        Party.change_hp(cmd['target'], wert) unless wert.nil?
      when 'actor_sp'  # XP 312: SP/MP ändern, Operand konstant oder aus Variable
        wert = actor_wert_operand(cmd)
        Party.change_mp(cmd['target'], wert) unless wert.nil?
      when 'actor_exp'  # XP 315: Erfahrung ändern, Operand konstant oder aus Variable
        wert = actor_wert_operand(cmd)
        Party.change_exp(cmd['target'], wert) unless wert.nil?
      when 'actor_level'  # XP 316: Stufe ändern, Operand konstant oder aus Variable
        wert = actor_wert_operand(cmd)
        Party.change_level(cmd['target'], wert) unless wert.nil?
      when 'state'  # Etappe 24: Zustand ändern (XP 313)
        zustand_befehl(cmd)
      when 'actor_param'  # Etappe 24: Parameter ändern (XP 317)
        parameter_befehl(cmd)
      when 'actor_name'   # Etappe 24: Held umbenennen (XP 320)
        namens_befehl(cmd)
      when 'actor_skill'  # XP 318: Fertigkeit lernen oder vergessen
        fertigkeit_befehl(cmd)
      when 'party_member'   # Etappe 20d (XP 129): {"cmd":"party_member","name":"arik","mode":"add"}
        mitglied(cmd)
      when 'name_input'   # Etappe 20e (XP 303): Held umbenennen
        max = cmd['max'] || NameInput::STANDARD_MAX
        abbruch = cmd['cancel'] != false
        # XP-Weg: wie command_303 nur Game_Temp füllen. XP::Scene_Map#update
        # ruft call_name und wechselt auf XP::Scene_Name, dessen Fenster aus
        # dem Script-Editor kommen. Das Warten übernimmt name_wartet?.
        if defined?(XPDialogBridge) && XPDialogBridge.aktiv?
          held = RGSS.data_id(:actors, cmd['actor'] || cmd['name'])
          if held
            $game_temp.name_calling = true
            $game_temp.name_actor_id = held
            $game_temp.name_max_char = max
            @name_wait = true
            return
          end
          # Unbekannter Held: XP setzt die Flags dann auch nicht (command_303
          # prüft $data_actors) - melden und weiterlaufen statt hängen.
          Rune::Log.warn("Namenseingabe: Held '#{cmd['actor'] || cmd['name']}' unbekannt")
        elsif defined?(Scene_Name)
          # A5: Steht Scene_Name, gehört ihr der Frame (Zeichenraster mit
          # Umlauten). Sie öffnet/schließt NameInput selbst, das Warten bleibt.
          szene = Scene_Name.new(cmd['actor'] || cmd['name'],
                                 max: max, cancel: abbruch)
          @name_wait = NameInput.active?
          # Unbekannter Held: keine Szene setzen, sonst steht ein leeres
          # Fenster über der Welt und niemand kann es schließen.
          @name_wait ? ($scene = szene) : szene.welt_fortsetzen
        else
          @name_wait = NameInput.start(cmd['actor'] || cmd['name'],
                                       max: max, cancel: abbruch)
        end
        return if @name_wait
      when 'shop'   # Etappe 20e (XP 302): Laden öffnen, blockiert bis Shop.close
        # XP-Weg: wie command_302 nur Game_Temp füllen (Waren im XP-Format
        # [typ, id, preisart, preis]). XP::Scene_Map#update ruft call_shop und
        # wechselt auf XP::Scene_Shop - die Fenster kommen aus dem Script-Editor.
        if defined?(XPDialogBridge) && XPDialogBridge.aktiv?
          waren = Array(cmd['goods']).filter_map { |w| ware_als_xp(w) }
          if waren.empty?
            Rune::Log.warn('Laden: keine gültige Ware im Befehl')
          else
            $game_temp.shop_calling = true
            $game_temp.shop_goods = waren
            @shop_wait = true
            return
          end
        elsif defined?(Scene_Shop)
          # A5: Scene_Shop statt Fenster, wenn die Szene geladen ist.
          szene = Scene_Shop.new(cmd['goods'])
          @shop_wait = Shop.active?
          # Leere/ungültige Warenliste: Laden bleibt zu, Welt läuft weiter.
          @shop_wait ? ($scene = szene) : szene.welt_fortsetzen
        else
          @shop_wait = Shop.start(cmd['goods'])
        end
        return if @shop_wait
      when 'heal'   # {"cmd":"heal"} = voll, {"cmd":"heal","amount":30}
        Party.heal_all(cmd.key?('amount') ? cmd['amount'].to_i : 0)
      when 'weather'   # {"cmd":"weather","name":"schnee","intensity":1.5} (Etappe 17h)
        Weather.set(cmd['name'] || 'kein', (cmd['intensity'] || 1.0).to_f)
      when 'menu'   # Etappe 20f (XP 351): Menü öffnen - über $game_temp, wie
                    # ein Script ($game_temp.menu_calling). Der Scene-Wechsel
                    # passiert im nächsten Frame (TempActions.tick).
        if defined?($game_temp) && $game_temp
          $game_temp.menu_calling = true
          Rune::Log.info('Interpreter: Menü angefordert ($game_temp.menu_calling)')
        else
          Rune::Log.warn('Interpreter: menu ohne $game_temp (Kopfloser Lauf?)')
        end
      when 'show_picture'   # Etappe 20f (XP 231): Bild zeigen
        Pictures.show(cmd['number'], cmd['name'], x: cmd['x'] || 0, y: cmd['y'] || 0,
                      zoom_x: cmd['zoom_x'] || 100, zoom_y: cmd['zoom_y'] || 100,
                      opacity: cmd['opacity'] || 255, blend: cmd['blend'] || 0,
                      origin: cmd['origin'] || 0)
      when 'move_picture'   # Etappe 20f (XP 232): Bild bewegen/skalieren
        Pictures.move(cmd['number'], x: cmd['x'], y: cmd['y'],
                      zoom_x: cmd['zoom_x'], zoom_y: cmd['zoom_y'],
                      opacity: cmd['opacity'], blend: cmd['blend'],
                      origin: cmd['origin'], frames: cmd['frames'] || 40)
      when 'rotate_picture'  # Etappe 20f (XP 233): Drehgeschwindigkeit in Grad/Frame
        Pictures.rotate(cmd['number'], speed: cmd['speed'] || 0)
      when 'tint_picture'    # Etappe 20f (XP 234): Bild tönen
        Pictures.tint(cmd['number'],
                      tone: { r: cmd['r'], g: cmd['g'], b: cmd['b'], gray: cmd['gray'] },
                      frames: cmd['frames'] || 40)
      when 'erase_picture'   # Etappe 20f (XP 235): Bild löschen
        Pictures.erase(cmd['number'])
      when 'shake'   # Etappe 20f (XP 225): Bildschirmwackeln über die Kamera
        # C11: optionaler Rotationsanteil (0..1); ohne Angabe 0.5 (beides).
        ScreenFx.shake(power: cmd['power'] || 5, speed: cmd['speed'] || 5,
                       frames: cmd['frames'] || 40,
                       rotation: cmd.key?('rotation') ? cmd['rotation'] : 0.5)
      when 'screen_tone'   # Etappe 20f (XP 223): Bildschirmton, frames = Übergang
        ScreenFx.tone(r: cmd['r'], g: cmd['g'], b: cmd['b'],
                      gray: cmd['gray'], frames: cmd['frames'])
      when 'flash'   # Etappe 20f (XP 224): Blitz (weiss/rot/gruen/blau/gelb)
        ScreenFx.flash(cmd['color'] || cmd['name'],
                       strength: cmd['strength'] || ScreenFx::MAX_STAERKE,
                       frames: cmd['frames'] || 20)
      when 'fade'   # {"cmd":"fade","direction":"aus","seconds":0.5} (Etappe 19d)
        Fade.start(cmd['direction'] || 'aus', cmd['seconds'] || 0.5)
      when 'input_number'   # Zahleneingabe (Etappe 19i, RPG Maker XP; 48: 1..8)
        digits = (cmd['digits'] || 1).to_i.clamp(1, 8)
        start = (cmd['initial'] || 0).to_i.clamp(0, 10**digits - 1)
        @num_input = { variable: cmd['name'].to_s, digits: digits,
                       ziffern: start.digits(10).then { |d| Array.new(digits) { |i| d[i] || 0 } }.reverse,
                       sel: 0, cancel: cmd['cancel'] != false }
        return
      when 'battle'   # Kampf-Grundgerüst (Etappe 19i, RPG Maker XP)
        if defined?(Battle)
          ok = Battle.start(cmd['name'], can_escape: cmd['can_escape'] != false,
                            can_lose: cmd['can_lose'] == true)
          if ok
            @battle_wait = true
            return
          end
        else
          Rune::Log.warn('Interpreter: battle ohne Battle-Modul übersprungen')
        end
      when 'loop'   # Schleife (Etappe 20c, XP 112/413)
        @stack.push(list: Array(cmd['commands']), index: 0, loop: true)
      when 'break'  # Schleife verlassen (Etappe 20c, XP 113)
        schleife_verlassen
      when 'label'  # Sprungmarke (Etappe 20c, XP 118) - zur Laufzeit nur Ziel
        nil
      when 'jump'   # Sprung zu Marke (Etappe 20c, XP 119)
        marken_sprung(cmd['name'])
      when 'exit_event'   # Event beenden (Etappe 20c, XP 115)
        @stack.clear
        return
      when 'erase_event'  # Event löschen (Etappe 20c, XP 116)
        erase_owner
        @stack.clear
        return
      when 'button_input' # Tasteneingabe (Etappe 20c, XP 105)
        tasten = Array(cmd['keys']).map(&:to_s).reject(&:empty?)
        if tasten.empty?
          Rune::Log.warn('Interpreter: button_input ohne Tasten übersprungen')
          Issues.report('Interpreter', 'button_input ohne Tasten')
        else
          @button_input = { variable: cmd['name'].to_s, keys: tasten }
          return
        end
      when 'common_event' # Gemeinsames Event aufrufen (Etappe 20c, XP 117)
        gemeinsames_event(cmd['name'])
      when 'text_options' # Fenster-Optionen (Etappe 20c, XP 104)
        MessageWindow.set(position: cmd['position'],
                          frame: cmd.key?('frame') ? !!cmd['frame'] : nil,
                          transparent: cmd.key?('transparent') ? !!cmd['transparent'] : nil)
      when 'move_route'   # Bewegungsroute (Etappe 19g, RPG Maker XP)
        route = Mover.start(cmd['target'], cmd['steps'], repeat: cmd['repeat'],
                            speed: cmd['speed'], code: cmd['code'])
        if route && cmd['wait']
          if cmd['repeat']
            Rune::Log.warn('Interpreter: move_route wait+repeat - Warten ' \
                           'würde nie enden (Route läuft endlos weiter)')
          else
            @route_wait = route
            return
          end
        end
      # Etappe 48: die 30 neuen XP-Befehle. Je Typ eine when-Zeile (Register-
      # Sync, tools/befehle_test.rb + sync_test.rb); die Wirkung liegt in der
      # EventRuntime-Registry, nicht in diesem Switch.
      # A7-Fix: JEDE Zeile braucht einen eigenen Rumpf. In Ruby teilt ein
      # leerer when-Zweig den Körper des nächsten NICHT (anders als C) - die
      # alte Kette aus 29 leeren Zweigen tat darum nichts, nur der letzte
      # Befehl lief. Betraf alle Karten-Events dieser Typen.
      when 'conditional_branch' then return if runtime_befehl(cmd)
      when 'change_weapons' then return if runtime_befehl(cmd)
      when 'change_armors' then return if runtime_befehl(cmd)
      when 'change_windowskin' then return if runtime_befehl(cmd)
      when 'change_battle_bgm' then return if runtime_befehl(cmd)
      when 'change_battle_end_me' then return if runtime_befehl(cmd)
      when 'scroll_map' then return if runtime_befehl(cmd)
      when 'change_map_settings' then return if runtime_befehl(cmd)
      when 'change_fog_color_tone' then return if runtime_befehl(cmd)
      when 'change_fog_opacity' then return if runtime_befehl(cmd)
      when 'show_animation' then return if runtime_befehl(cmd)
      when 'change_transparent_flag' then return if runtime_befehl(cmd)
      when 'wait_for_move_completion' then return if runtime_befehl(cmd)
      when 'prepare_transition' then return if runtime_befehl(cmd)
      when 'stop_se' then return if runtime_befehl(cmd)
      when 'change_equipment' then return if runtime_befehl(cmd)
      when 'change_actor_class' then return if runtime_befehl(cmd)
      when 'change_actor_graphic' then return if runtime_befehl(cmd)
      when 'change_enemy_hp' then return if runtime_befehl(cmd)
      when 'change_enemy_sp' then return if runtime_befehl(cmd)
      when 'change_enemy_state' then return if runtime_befehl(cmd)
      when 'enemy_recover_all' then return if runtime_befehl(cmd)
      when 'enemy_appearance' then return if runtime_befehl(cmd)
      when 'enemy_transform' then return if runtime_befehl(cmd)
      when 'show_battle_animation' then return if runtime_befehl(cmd)
      when 'deal_damage' then return if runtime_befehl(cmd)
      when 'force_action' then return if runtime_befehl(cmd)
      when 'abort_battle' then return if runtime_befehl(cmd)
      when 'game_over' then return if runtime_befehl(cmd)
      when 'return_to_title_screen' then return if runtime_befehl(cmd)
      else
        Rune::Log.warn("Interpreter: unbekanntes Kommando '#{cmd['cmd']}' übersprungen")
        Issues.report('Interpreter', "unbekanntes Kommando '#{cmd['cmd']}'")
      end
    end

    # Nichts mehr auf dem Stapel und keine Eingabe offen: Fenster zu.
    @lines = [] if @stack.empty? && @message.nil?
  end

  private

  # Etappe 20d: Variable setzen/rechnen (XP 122). Neu ist `op` mit
  # set/add/sub/mul/div/mod; `value` ist dann der Operand. Die Altform ohne
  # `op` (value setzt, add addiert) bleibt gültig - der Editor stellt sie beim
  # nächsten Übernehmen um.
  #
  # Operatoren als Tabelle statt case: sync_test liest alle "when"-Zeilen mit
  # 4er-Einzug als Operator-Tabelle von compare_variable.
  VARIABLE_OPS = {
    'set' => ->(_v, x) { x },
    'add' => ->(v, x) { v + x },
    'sub' => ->(v, x) { v - x },
    'mul' => ->(v, x) { v * x },
    'div' => ->(v, x) { v / x },
    'mod' => ->(v, x) { v % x }
  }.freeze

  # A8/B-2: dünne Brücke zur echten RGSS-Befehlsausführung. Übersetzt den
  # JSON-Befehl nach RPG::EventCommand und lässt ihn von XP::Interpreter
  # (063-069) über die B-1-$game_*-Objekte ausführen. Rückgabe truthy = von
  # der XP-Brücke erledigt; nil = nicht zuständig (Engine-Fallback bleibt).
  # So trägt der XP-Interpreter die Kernbefehle, die Engine koordiniert
  # weiter Stapel/Verzweigung/Fenster (Übergangsgerüst bis B-3/B-5).
  # A7-Fix: ein Befehl der EventRuntime-Registry. true = die Liste wartet
  # (blockierender Befehl), false = weiter zum nächsten Befehl.
  def runtime_befehl(cmd)
    EventRuntime.execute(cmd, self) == :wait
  end

  def xp_ausfuehren(cmd)
    return nil unless defined?(XPCommandBridge) && XPCommandBridge.interpreter_ready?

    XPCommandBridge.execute(cmd)
  end

  def apply_variable(cmd)
    name = cmd['name']
    return Rune::Log.warn("Interpreter: variable ohne name") unless name
    v = GameState.variable(name)
    if cmd.key?('op')
      op = cmd['op'].to_s
      rechner = VARIABLE_OPS[op]
      if rechner.nil?
        Rune::Log.warn("Interpreter: unbekannte Variable-Operation '#{op}'")
        Issues.report('Interpreter', "variable: Operation '#{op}' unbekannt")
        return false
      end
      operand = operand_fuer(cmd, v)
      if operand.nil?
        return false
      end
      if %w[div mod].include?(op) && operand.zero?
        Rune::Log.warn("Interpreter: variable #{op} durch 0 bei '#{name}' ignoriert")
        Issues.report('Interpreter', "variable '#{name}': #{op} durch 0")
        return false
      end
      GameState.set_variable(name, rechner.call(v, operand))
      return true
    end
    v = cmd['value'].to_f if cmd.key?('value')
    v = v + cmd['add'].to_f if cmd.key?('add')
    GameState.set_variable(name, v)
  end

  # A7 (XP 202 / Rune3D 18f): eine Figur auf der Karte versetzen. Ohne
  # `target` gilt der Spieler (alte move_player-Karten). `y` ist die XP-
  # Kartenebene und damit Welt-z; `z` bleibt als Rune3D-Name gültig.
  # `relative` versetzt um die Angabe statt sie absolut zu setzen.
  def figur_versetzen(cmd)
    figur = Characters.adresse(cmd, @owner)
    schluessel = cmd['event_id'] || cmd['character'] || cmd['target'] || 'player'
    if figur.nil?
      Rune::Log.warn("Interpreter: #{cmd['cmd']} - Figur '#{schluessel}' nicht gefunden")
      Issues.report('Interpreter', "#{cmd['cmd']}: Figur '#{schluessel}' nicht gefunden")
      return false
    end
    pos = Characters.position(figur)
    return false unless pos

    x = cmd.key?('x') ? cmd['x'].to_f : nil
    z = cmd.key?('z') ? cmd['z'].to_f : (cmd.key?('y') ? cmd['y'].to_f : nil)
    if cmd['relative']
      x = pos[0].to_f + x.to_f
      z = pos[2].to_f + z.to_f
    end
    richtung = cmd.key?('direction') ? cmd['direction'].to_i : nil
    Characters.versetze(figur, x, z, richtung: richtung)
  end

  # Self-Switch (Etappe 19d, RPG Maker XP): Schalter A-D, die nur für das
  # auslösende Event gelten. Ohne Besitzer (z. B. Intro-Aufruf) sind sie
  # sinnlos - dann warnen und überspringen bzw. den Sonst-Zweig nehmen.
  def apply_self_switch(cmd)
    key = @owner.respond_to?(:self_switch_key) ? @owner.self_switch_key : nil
    unless key
      Rune::Log.warn('Interpreter: self_switch ohne Event-Besitzer ignoriert')
      Issues.report('Interpreter', 'self_switch ohne Besitzer')
      return
    end
    GameState.set_self_switch(key, cmd['letter'], !!cmd['value'])
  end

  def self_switch_zutrifft?(cmd)
    key = @owner.respond_to?(:self_switch_key) ? @owner.self_switch_key : nil
    unless key
      Rune::Log.warn('Interpreter: if_self_switch ohne Besitzer -> Sonst-Zweig')
      return false
    end
    GameState.self_switch(key, cmd['letter']) == !!cmd['value']
  end

  # Etappe 20c: innerste Schleife verlassen (XP 113). Ohne Schleife warnen -
  # der Befehl hat dann keine Wirkung, soll aber nichts kaputt machen.
  def schleife_verlassen
    tiefe = @stack.rindex { |rahmen| rahmen[:loop] }
    unless tiefe
      Rune::Log.warn('Interpreter: break ohne Schleife ignoriert')
      Issues.report('Interpreter', 'break ohne Schleife')
      return false
    end
    # Die Schleife selbst und alles, was in ihr noch offen ist, verlassen.
    @stack.slice!(tiefe..)
    true
  end

  # Etappe 20c: Sprung zur Marke im AKTUELLEN Block (XP 119 sucht ebenfalls
  # nur dort). Hinter der Marke geht es weiter; fehlt sie, bleibt der
  # Laufzeiger stehen und der Fund landet im Issue-Backlog.
  def marken_sprung(name)
    rahmen = @stack.last
    ziel = name.to_s
    return false unless rahmen

    treffer = rahmen[:list].index do |x|
      x.is_a?(Hash) && x['cmd'] == 'label' && x['name'].to_s == ziel
    end
    if treffer
      rahmen[:index] = treffer + 1
      true
    else
      Rune::Log.warn("Interpreter: Marke '#{ziel}' nicht gefunden")
      Issues.report('Interpreter', "Marke '#{ziel}' nicht gefunden")
      false
    end
  end

  # Etappe 20c: Event löschen (XP 116) - nur das auslösende Event, und nur
  # bis zum nächsten Kartenwechsel (wie XP: die Karte lädt die Events neu).
  def erase_owner
    unless @owner.respond_to?(:erase!)
      Rune::Log.warn('Interpreter: erase_event ohne Event-Besitzer ignoriert')
      Issues.report('Interpreter', 'erase_event ohne Besitzer')
      return false
    end
    @owner.erase!
    Rune::Log.info("Event '#{@owner.respond_to?(:name) ? @owner.name : '?'}' gelöscht")
    true
  end

  # Etappe 20c: Gemeinsames Event aufrufen (XP 117). Die Befehle laufen im
  # selben Interpreter weiter; das aufrufende Event setzt danach fort.
  # Unbekannte Namen und zu tiefe Aufrufketten werden gemeldet und
  # übersprungen (kein Absturz, kein Hänger).
  def gemeinsames_event(name)
    ziel = name.to_s
    if ziel.empty?
      Rune::Log.warn('Interpreter: common_event ohne name übersprungen')
      Issues.report('Interpreter', 'common_event ohne name')
      return false
    end
    tiefe = @stack.count { |r| r[:common] }
    if tiefe >= CommonEvents::MAX_TIEFE
      Rune::Log.warn("Interpreter: common_event '#{ziel}' zu tief verschachtelt")
      Issues.report('Interpreter', "common_event '#{ziel}' zu tief verschachtelt")
      return false
    end
    eintrag = Database.common_event(ziel)
    befehle = eintrag && eintrag['commands']
    unless befehle.is_a?(Array)
      Rune::Log.warn("Interpreter: gemeinsames Event '#{ziel}' fehlt")
      Issues.report('Interpreter', "gemeinsames Event '#{ziel}' fehlt")
      return false
    end
    @stack.push(list: befehle, index: 0, common: ziel)
    true
  end

  # Die when-Zeilen mit 4er-Einzug sind zugleich die Vergleichsoperator-Tabelle
  # für tools/sync_test.rb (MapCheck::VERGLEICH) - deshalb steht der case hier
  # und nicht in einem zweiten Helfer.
  def compare_variable(cmd)
    a = GameState.variable(cmd['name'])
    b = (cmd['value'] || 0).to_f
    case cmd['op']
    when '==' then a == b
    when '!=' then a != b
    when '>'  then a > b
    when '>=' then a >= b
    when '<'  then a < b
    when '<=' then a <= b
    else Rune::Log.warn("Interpreter: unbekannter Vergleich '#{cmd['op']}'"); false
    end
  end

  # Etappe 20d: ein Vergleich für alle Quellen (Variable, Gold, Item).
  # Bewusst als Tabelle statt als zweites case: sync_test liest die when-
  # Zeilen mit 4er-Einzug als Vergleichsoperator-Tabelle (MapCheck::VERGLEICH)
  # aus, und die darf nur an EINER Stelle stehen (compare_variable).
  VERGLEICHE = {
    '==' => ->(a, b) { a == b },
    '!=' => ->(a, b) { a != b },
    '>'  => ->(a, b) { a > b },
    '>=' => ->(a, b) { a >= b },
    '<'  => ->(a, b) { a < b },
    '<=' => ->(a, b) { a <= b }
  }.freeze

  def compare_zahl(a, op, b)
    vgl = VERGLEICHE[op.to_s]
    unless vgl
      Rune::Log.warn("Interpreter: unbekannter Vergleich '#{op}'")
      return false
    end
    vgl.call(a, b)
  end

  # Etappe 21: BGM/BGS starten (XP 241/245). Lautstärke 0..100 wie RGSS,
  # Pitch 50..150 %. Eine vorhandene Datei hat Vorrang (AudioFiles); ohne
  # Datei bleibt der prozedurale Klang - das macht Audio.* schon selbst.
  # XP 243/244/247/248: Der Merker liegt in $game_system (Etappe 22) und ist
  # fluechtig. Ohne RGSS-Schicht (kopfloser Lauf) bleibt der Befehl still.
  def ton_merker(cmd)
    return false unless defined?($game_system) && $game_system

    methoden = case cmd['cmd']
               when 'save_bgm'       then %i[bgm_memorize]
               when 'resume_bgm'     then %i[bgm_restore]
               when 'memorize_audio' then %i[bgm_memorize bgs_memorize]
               when 'restore_audio'  then %i[bgm_restore bgs_restore]
               else []
               end
    methoden.each { |m| $game_system.public_send(m) if $game_system.respond_to?(m) }
    !methoden.empty?
  end

  def ton_abspielen(cmd, spur)
    name = cmd['name'].to_s.strip
    if name.empty?
      Rune::Log.warn('Interpreter: Ton-Befehl ohne Namen ignoriert')
      Issues.report('Interpreter', 'Ton-Befehl ohne Namen ignoriert')
      return false
    end
    laut = (cmd['volume'].nil? ? 100.0 : cmd['volume'].to_f).clamp(0.0, 100.0)
    pitch = (cmd['pitch'].nil? ? 100.0 : cmd['pitch'].to_f).clamp(50.0, 150.0).round
    if defined?(Audio) && Audio.respond_to?(spur == :bgm ? :bgm_play : :bgs_play)
      if spur == :bgm
        Audio.bgm_play(name, laut, pitch)
      else
        Audio.bgs_play(name, laut, pitch)
      end
      return true
    end
    if defined?(Rune::Sound) && Rune::Sound.respond_to?(:loop)
      Rune::Sound.loop(name, laut / 100.0)
      return true
    end
    Rune::Log.warn('Interpreter: Ton-Schicht fehlt, Befehl ignoriert')
    false
  end

  # Etappe 21: BGM/BGS ausblenden (XP 242/246). Dauer in Sekunden (0 = sofort);
  # gerechnet wird im Engine-Takt (AudioFiles.update), nicht im Interpreter.
  # Audio.bgm_fade/bgs_fade erwarten wie RGSS Millisekunden.
  def ton_ausblenden(cmd, spur)
    sekunden = (cmd['seconds'].nil? ? 1.0 : cmd['seconds'].to_f).clamp(0.0, 600.0)
    methode = spur == :bgm ? :bgm_fade : :bgs_fade
    if defined?(Audio) && Audio.respond_to?(methode)
      Audio.public_send(methode, sekunden * 1000.0)
      return true
    end
    Rune::Log.warn('Interpreter: Ton-Schicht fehlt, Fade ignoriert')
    Issues.report('Interpreter', 'Ton-Schicht fehlt, Fade ignoriert')
    false
  end

  # Etappe 20d: Timer (XP 124). "start" setzt die Restzeit (Sekunden), "stop"
  # hält an und löscht sie; die Anzeige hängt nur an $game_system.timer_working
  # (XP zeigt das Fenster automatisch, solange der Timer läuft).
  def timer_steuern(cmd)
    modus = (cmd['mode'] || 'start').to_s.downcase
    unless defined?($game_system) && $game_system.respond_to?(:timer_start)
      Rune::Log.warn('Interpreter: timer ohne $game_system ignoriert')
      Issues.report('Interpreter', 'timer ohne $game_system')
      return false
    end
    # Bewusst if/elsif statt case: sync_test liest alle "when"-Zeilen mit
    # 4er-Einzug als Operator-Tabelle von compare_variable.
    sekunden = (cmd['seconds'] || 0).to_f
    if modus != 'start' && modus != 'stop'
      Rune::Log.warn("Interpreter: timer-Modus '#{modus}' unbekannt (start/stop)")
      Issues.report('Interpreter', "timer-Modus '#{modus}' unbekannt")
      return false
    end
    if modus == 'start' && sekunden > 0
      $game_system.timer_start(sekunden)
      Rune::Log.info("Timer gestartet: #{sekunden} s")
    else
      # "stop" und "start" mit 0 s: laufenden Timer anhalten und löschen.
      Rune::Log.warn('Interpreter: timer start ohne Sekunden -> stop') if modus == 'start'
      $game_system.timer_working = false
      $game_system.timer = 0
      Rune::Log.info('Timer gestoppt') if modus == 'stop'
    end
    true
  end

  # Etappe 20d: Operand des variable-Befehls (XP 122, Quellen). Ohne `source`
  # gilt "const" (der Wert aus `value`). Rückgabe nil = Quelle unbekannt oder
  # unbrauchbar (dann bleibt die Variable stehen).
  QUELLEN = {
    'const' => ->(cmd, _v) { (cmd['value'] || 0).to_f },
    'random' => lambda { |cmd, _v|
      obergrenze = (cmd['value'] || 0).to_i
      if obergrenze <= 0
        Rune::Log.warn('Interpreter: variable random ohne Obergrenze')
        Issues.report('Interpreter', 'variable random ohne Obergrenze (> 0)')
        next nil
      end
      rand(obergrenze).to_f
    },
    'self' => ->(_cmd, v) { v },
    'variable' => lambda { |cmd, _v|
      quelle = cmd['src'].to_s.strip
      if quelle.empty?
        Rune::Log.warn('Interpreter: variable-Quelle ohne src')
        Issues.report('Interpreter', 'variable-Quelle ohne src')
        next nil
      end
      GameState.variable(quelle).to_f
    },
    'item' => lambda { |cmd, _v|
      quelle = cmd['src'].to_s.strip
      if quelle.empty? || !defined?(Party) || !Party.respond_to?(:item_count)
        Rune::Log.warn('Interpreter: variable-Itemquelle ohne src')
        Issues.report('Interpreter', 'variable-Itemquelle ohne src')
        next nil
      end
      Party.item_count(quelle).to_f
    },
    # A7 (XP 122): Heldenwert, Gegnerwert, Figur auf der Karte, Spielzähler.
    # `src` nennt den Helden/Gegner/die Figur, `param` den Wert (XP-Name).
    'actor' => lambda { |cmd, _v|
      name = (cmd['src'] || cmd['actor'] || cmd['actor_id']).to_s.strip
      held = defined?(Party) ? Party.held(name) : nil
      if held.nil?
        Rune::Log.warn("Interpreter: variable-Heldenquelle '#{name}' unbekannt")
        Issues.report('Interpreter', "variable-Heldenquelle '#{name}' unbekannt")
        next nil
      end
      wert = Operands.held_wert(held, cmd['param'] || cmd['parameter'])
      if wert.nil?
        Rune::Log.warn("Interpreter: variable-Heldenwert '#{cmd['param']}' unbekannt")
        Issues.report('Interpreter', "variable-Heldenwert '#{cmd['param']}' unbekannt")
      end
      wert
    },
    'enemy' => lambda { |cmd, _v|
      slot = (cmd['src'] || cmd['enemy_slot'] || cmd['slot'] || 0).to_i
      gegner = defined?(Battle) ? Battle.enemy_slot(slot) : nil
      if gegner.nil?
        Rune::Log.warn("Interpreter: variable-Gegnerquelle #{slot} ohne Kampf")
        Issues.report('Interpreter', "variable-Gegnerquelle #{slot} ohne Kampf")
        next nil
      end
      wert = Operands.gegner_wert(gegner, cmd['param'] || cmd['parameter'])
      if wert.nil?
        Rune::Log.warn("Interpreter: variable-Gegnerwert '#{cmd['param']}' unbekannt")
        Issues.report('Interpreter', "variable-Gegnerwert '#{cmd['param']}' unbekannt")
      end
      wert
    },
    'character' => lambda { |cmd, interp_owner|
      figur = Characters.find(cmd['src'] || cmd['character'] || cmd['event_id'], interp_owner)
      if figur.nil?
        Rune::Log.warn("Interpreter: variable-Figur '#{cmd['src']}' nicht gefunden")
        Issues.report('Interpreter', "variable-Figur '#{cmd['src']}' nicht gefunden")
        next nil
      end
      wert = Operands.figur_wert(figur, cmd['param'] || cmd['parameter'])
      if wert.nil?
        Rune::Log.warn("Interpreter: variable-Figurwert '#{cmd['param']}' unbekannt")
        Issues.report('Interpreter', "variable-Figurwert '#{cmd['param']}' unbekannt")
      end
      wert
    },
    'other' => lambda { |cmd, _v|
      wert = Operands.anderer_wert(cmd['param'] || cmd['parameter'] || cmd['src'])
      if wert.nil?
        Rune::Log.warn("Interpreter: variable-Zähler '#{cmd['param']}' unbekannt")
        Issues.report('Interpreter', "variable-Zähler '#{cmd['param']}' unbekannt")
      end
      wert
    }
  }.freeze

  # A7: der XP-Katalog nennt die Konstante "constant", die Engine "const".
  # Beide schreiben dasselbe Feld; alte Karten bleiben unverändert gültig.
  QUELLEN_ALIAS = { 'constant' => 'const', 'const' => 'const' }.freeze

  def operand_fuer(cmd, aktueller_wert)
    quelle = cmd.key?('source') ? cmd['source'].to_s.strip.downcase : 'const'
    quelle = 'const' if quelle.empty?
    quelle = QUELLEN_ALIAS.fetch(quelle, quelle)
    rechner = QUELLEN[quelle]
    if rechner.nil?
      Rune::Log.warn("Interpreter: variable-Quelle '#{quelle}' unbekannt")
      Issues.report('Interpreter', "variable-Quelle '#{quelle}' unbekannt")
      return nil
    end
    # Die Figur-Quelle braucht den Besitzer ("dieses Event"); alle anderen
    # Quellen lesen ihren zweiten Parameter als bisherigen Variablenwert.
    zweiter = quelle == 'character' ? @owner : aktueller_wert
    rechner.call(cmd, zweiter)
  end

  # Etappe 24 (XP 313): Zustand hinzufügen oder entfernen. Ziel ist wie bei
  # 311/312/315/316 "alle" oder ein Held; der Zustand darf ID oder Name sein.
  # Unbekannte Zustände und ein voller Zustandsblock landen als Warnung im Log
  # und im Issue-Backlog - so bleibt ein Tippfehler im Editor sichtbar.
  def zustand_befehl(cmd)
    zustand = cmd['name'].to_s.strip
    if zustand.empty?
      Rune::Log.warn('Interpreter: state ohne name')
      Issues.report('Interpreter', 'state ohne name')
      return
    end
    modus = cmd.key?('mode') ? cmd['mode'].to_s.strip.downcase : 'add'
    modus = 'add' if modus.empty?
    unless %w[add remove].include?(modus)
      Rune::Log.warn("Interpreter: state-Modus '#{modus}' unbekannt")
      Issues.report('Interpreter', "state-Modus '#{modus}' unbekannt")
      return
    end
    turns = cmd.key?('turns') ? cmd['turns'].to_i : nil
    ergebnis = Party.change_state(cmd['actor'], zustand, mode: modus, turns: turns)
    case ergebnis
    when :unbekannt
      Rune::Log.warn("Interpreter: Zustand '#{zustand}' nicht in database.json")
      Issues.report('Interpreter', "state '#{zustand}' nicht in database.json")
    when :voll
      Rune::Log.warn("Interpreter: Zustand '#{zustand}' passt nicht mehr (max. 8)")
      Issues.report('Interpreter', "state '#{zustand}': alle Ziele haben schon 8 Zustände")
    end
  end

  # XP 317: max_hp/max_mp/atk/def/spi/agi um einen konstanten oder aus einer
  # Variable gelesenen Operand ändern.
  def parameter_befehl(cmd)
    parameter = cmd['param'].to_s.strip
    if parameter.empty?
      Rune::Log.warn('Interpreter: actor_param ohne param')
      Issues.report('Interpreter', 'actor_param ohne param')
      return
    end
    wert = actor_wert_operand(cmd)
    return if wert.nil?

    ergebnis = Party.change_param(cmd['actor'], parameter, wert)
    return unless ergebnis == :unbekannt

    Rune::Log.warn("Interpreter: actor_param '#{parameter}' unbekannt")
    Issues.report('Interpreter',
                  "actor_param '#{parameter}' unbekannt (erlaubt: #{Party::PARAMETER.join(', ')})")
  end

  # Operand fuer XP-Heldenwertbefehle 311/312/315/316/317. Alte Karten ohne
  # source bleiben Konstanten; variable liest den benannten GameState-Wert.
  def actor_wert_operand(cmd)
    quelle = cmd.key?('source') ? cmd['source'].to_s.strip.downcase : 'const'
    quelle = 'const' if quelle.empty?
    return (cmd['amount'] || 0).to_i if quelle == 'const'

    if quelle == 'variable'
      name = cmd['src'].to_s.strip
      if name.empty?
        Rune::Log.warn("Interpreter: #{cmd['cmd']} Variable-Quelle ohne src")
        Issues.report('Interpreter', "#{cmd['cmd']} Variable-Quelle ohne src")
        return nil
      end
      return GameState.variable(name).to_i
    end

    Rune::Log.warn("Interpreter: #{cmd['cmd']} Quelle '#{quelle}' unbekannt (const/variable)")
    Issues.report('Interpreter', "#{cmd['cmd']} Quelle '#{quelle}' unbekannt (const/variable)")
    nil
  end

  # Etappe 24 (XP 320): einen Helden umbenennen. XP kennt nur einzelne Helden -
  # "alle" ist hier deshalb ein Fehler und keine Sammelaktion.
  def namens_befehl(cmd)
    ziel = cmd['actor'].to_s.strip
    neuer = cmd['name'].to_s.strip
    if neuer.empty?
      Rune::Log.warn('Interpreter: actor_name ohne name')
      Issues.report('Interpreter', 'actor_name ohne name')
      return
    end
    if ziel.empty? || ziel.casecmp?('alle')
      Rune::Log.warn('Interpreter: actor_name braucht genau einen Helden')
      Issues.report('Interpreter', 'actor_name braucht genau einen Helden')
      return
    end
    held = Party.ziel_actors(ziel).first
    if held.nil? || Party.rename(held.id, neuer).nil?
      Rune::Log.warn("Interpreter: actor_name '#{ziel}' nicht in der Party")
      Issues.report('Interpreter', "actor_name '#{ziel}' nicht in der Party")
    end
  end

  # XP 318: Fertigkeit per Datenbank-ID oder Name bei einem Held/der ganzen
  # Party lernen oder vergessen; doppelte Aktionen bleiben folgenlos.
  def fertigkeit_befehl(cmd)
    name = cmd['name'].to_s.strip
    if name.empty?
      Rune::Log.warn('Interpreter: actor_skill ohne name')
      Issues.report('Interpreter', 'actor_skill ohne name')
      return
    end
    modus = cmd.key?('mode') ? cmd['mode'].to_s.strip.downcase : 'add'
    modus = 'add' if modus.empty?
    unless %w[add remove].include?(modus)
      Rune::Log.warn("Interpreter: actor_skill-Modus '#{modus}' unbekannt")
      Issues.report('Interpreter', "actor_skill-Modus '#{modus}' unbekannt (add/remove)")
      return
    end
    ergebnis = Party.change_skill(cmd['actor'], name, mode: modus)
    case ergebnis
    when :unbekannt
      Rune::Log.warn("Interpreter: Fertigkeit '#{name}' nicht in database.json")
      Issues.report('Interpreter', "actor_skill '#{name}' nicht in database.json")
    when :ziel_unbekannt
      ziel = cmd['actor'].to_s.strip
      Rune::Log.warn("Interpreter: Actor '#{ziel}' bei actor_skill nicht in der Party")
      Issues.report('Interpreter', "actor_skill Ziel '#{ziel}' nicht in der Party")
    end
  end

  # Etappe 20d (XP 129, Kommando "Mitglieder ändern"): add/remove. XP kennt
  # nur add/remove; alles andere landet im Issue-Backlog, damit ein Tippfehler
  # im Karteneditor nicht still das Team umbaut.
  # Eine Ware des JSON-Befehls in das XP-Format [typ, id, preisart, preis]
  # (command_302). Der JSON-Befehl nennt Items beim Namen/bei der String-ID;
  # XP braucht den Integer-Index. 'weapon'/'armor' wählen den Warentyp, ohne
  # Angabe gilt Item (wie bisher). 'price' gesetzt = eigener Preis (preisart 1),
  # sonst Datenbankpreis (preisart 0). Unbekannte Ware -> nil (fällt raus).
  def ware_als_xp(ware)
    return nil unless ware.is_a?(Hash)

    typ = case ware['kind'].to_s.strip.downcase
          when 'weapon' then 1
          when 'armor'  then 2
          else 0
          end
    sammlung = { 0 => :items, 1 => :weapons, 2 => :armors }[typ]
    schluessel = ware['item'] || ware['id'] || ware['name']
    index = RGSS.data_id(sammlung, schluessel)
    if index.nil?
      Rune::Log.warn("Interpreter: Laden-Ware '#{schluessel}' nicht in der Datenbank")
      Issues.report('Interpreter', "Laden-Ware '#{schluessel}' nicht in der Datenbank")
      return nil
    end
    preis = ware['price']
    preisart = preis.nil? || preis.to_s.strip.empty? ? 0 : 1
    [typ, index, preisart, preis.to_i]
  end

  def mitglied(cmd)
    modus = cmd.key?('mode') ? cmd['mode'].to_s.strip.downcase : 'add'
    modus = 'add' if modus.empty?
    name = cmd['name'].to_s.strip
    if name.empty?
      Rune::Log.warn("Interpreter: party_member ohne name")
      Issues.report('Interpreter', 'party_member ohne name')
      return
    end
    ergebnis = case modus
               when 'add'    then Party.member_add(name)
               when 'remove' then Party.member_remove(name)
               else
                 Rune::Log.warn("Interpreter: party_member-Modus '#{modus}' unbekannt")
                 Issues.report('Interpreter', "party_member-Modus '#{modus}' unbekannt")
                 return
               end
    case ergebnis
    when :unbekannt
      Rune::Log.warn("Interpreter: party_member '#{name}' nicht in der Datenbank")
      Issues.report('Interpreter', "party_member '#{name}' nicht in der Datenbank")
    when :letzter
      Rune::Log.warn("Interpreter: party_member '#{name}' ist das letzte Mitglied")
      Issues.report('Interpreter', "party_member: '#{name}' ist das letzte Mitglied und bleibt")
    end
  end

  # Etappe 20d: "Wenn Actor" - XP fragt $game_party.actors, also die
  # Mitgliederliste (Party.actors, seit party_member veraenderbar).
  def actor_im_team?(name)
    id = name.to_s.strip
    return false if id.empty?
    return false unless defined?(Party) && Party.respond_to?(:find)
    !Party.find(id).nil?
  end

  # Etappe 20d: "Wenn Taste" (XP 111, Quelle Button) - wie XP Input.trigger?
  # gilt nur der Frame, in dem die Taste gedrückt wurde. Ohne Eingabeschicht
  # (kopfloser Test) ist die Bedingung falsch.
  def taste_gedrueckt?(name)
    taste = name.to_s.strip
    return false if taste.empty?
    return false unless defined?(Rune::Input)
    eingabe = Rune::Input
    return eingabe.pressed?(taste.to_sym) if eingabe.respond_to?(:pressed?)
    return eingabe.down?(taste.to_sym) if eingabe.respond_to?(:down?)
    false
  end

  # Etappe 20d: "Wenn Script" - der Ausdruck liefert selbst den Wahrheitswert
  # (XP 111, Seite "Script"). Fehler gelten als falsch.
  def script_zutreffend?(cmd)
    code = cmd['code'].to_s
    if code.strip.empty?
      Rune::Log.warn('Interpreter: if_script ohne code -> Sonst-Zweig')
      return false
    end
    !!Scripts.eval_code(cmd['name'] || 'bedingung', code, self, @owner)
  end

  # Etappe 20d: 134/135/136 - Speichern/Menü/Zufallskämpfe erlauben oder
  # sperren. Die Sperren liegen in $game_system (RGSS) und landen im Spielstand.
  def zugriff_setzen(cmd, feld)
    erlaubt = cmd.key?('allowed') ? !!cmd['allowed'] : true
    unless defined?($game_system) && $game_system.respond_to?("#{feld}=")
      Rune::Log.warn("Interpreter: #{cmd['cmd']} ohne $game_system ignoriert")
      Issues.report('Interpreter', "#{cmd['cmd']} ohne $game_system")
      return false
    end
    $game_system.public_send("#{feld}=", !erlaubt)
    Rune::Log.info("Zugriff: #{feld} = #{!erlaubt}")
    true
  end

  # Nächste Zeile zeigen. Nach der letzten Zeile bleibt der Text sichtbar
  # (Kombi-Fenster): erst der nächste Befehl entscheidet, ob das Fenster
  # zugeht, weil eine Wahl darunter folgt oder der Block endet.
  def advance_text
    if Rune::Input.pressed?(:e) || Rune::Input.pressed?(:space) ||
       Rune::Input.pressed?(:enter)
      if @message.size > 1
        @message = @message[1..]
        @lines = @message
      else
        @message = nil
      end
    end
  end

  # Wahl treffen: Pfeiltasten (oder Mausklick), E/Enter bestätigt.
  # Der gewählte Zweig wird auf den Stack gelegt und läuft weiter.
  # Abbruch (Z5, XP "When Cancel"): Esc nur bei erlaubtem cancel -
  # "verzweigung" führt den eigenen Zweig, eine Zahl bestätigt wie
  # diese Option; "aus" (XP-Default) ignoriert Esc komplett.
  def advance_choices
    c = @choices
    n = c[:options].size
    abbruch = false
    if c[:cancel] != :aus && Rune::Input.pressed?(:escape)
      if c[:cancel] == :verzweigung
        zweige = c[:cancel_branch]
        @choices = nil
        Rune::Sound.play('ablehnen', 0.7)
        @stack.push(list: zweige, index: 0)
        return
      end
      # cancel ist eine Optionsnummer (0-basiert, in cancel_modus geprüft).
      c[:sel] = c[:cancel]
      abbruch = true
    end
    unless abbruch
      if Rune::Input.pressed?(:up)
        c[:sel] = (c[:sel] - 1 + n) % n
        Rune::Sound.play('klick', 0.5)
      elsif Rune::Input.pressed?(:down)
        c[:sel] = (c[:sel] + 1) % n
        Rune::Sound.play('klick', 0.5)
      end
      return unless Rune::Input.pressed?(:e) || Rune::Input.pressed?(:space) ||
                    Rune::Input.pressed?(:enter)
    end
    branch = c[:branches][c[:sel]] || []
    @choice_index = c[:sel]
    @choices = nil
    Rune::Sound.play('klick', 0.7)
    # Leere Zweige (Rpg::EventCommands liest nur choice_index) bekommen keinen
    # Rahmen - sonst gilt der Interpreter einen Frame lang als belegt.
    @stack.push(list: branch, index: 0) unless branch.empty?
  end

  # XP-konformer Abbruch-Modus eines Wahlbefehls (Z5): abwesend/false/
  # "aus" = nicht erlaubt (XP-Default), "verzweigung" = eigener Abbruch-
  # Zweig (XP 403), Zahl N (0-basiert, auch als Ziffernstring) = Esc
  # verhält sich wie Option N. Unbekannte Werte und Zahlen ausserhalb
  # der Optionen fallen auf "nicht erlaubt" zurück und werden geloggt
  # (MapCheck meldet beides zusätzlich statisch).
  def cancel_modus(roh, anzahl)
    # Bewusst if/elsif statt case: sync_test liest when-Zeilen mit
    # 4er-Einzug als Operator-Vergleiche (MapCheck::VERGLEICH) aus.
    if roh.nil? || roh == false || roh == 'aus'
      :aus
    elsif roh == true || roh == 'verzweigung'
      # true ist das Synonym von "verzweigung" (Editor zeigt es so an,
      # MapCheck und Issue-Scan lassen es zu).
      :verzweigung
    elsif roh.is_a?(Integer)
      if roh >= 0 && roh < anzahl
        roh
      else
        Rune::Log.warn("Interpreter: choices cancel=#{roh} ausserhalb 0...#{anzahl - 1}, behandelt wie aus")
        :aus
      end
    elsif roh.is_a?(String)
      n = Integer(roh, 10, exception: false)
      if n && n >= 0 && n < anzahl
        n
      else
        Rune::Log.warn("Interpreter: choices cancel='#{roh}' unbekannt, behandelt wie aus")
        :aus
      end
    else
      Rune::Log.warn("Interpreter: choices cancel=#{roh.inspect} unbekannt, behandelt wie aus")
      :aus
    end
  end
end
