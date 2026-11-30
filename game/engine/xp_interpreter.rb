#encoding: utf-8
# ============================================================================
#  XP-Interpreter-Lader (ROADMAP A8 / Schritt B-2).
#
#  Die XP-Defaultscripts 063-069 (Interpreter 1-7) werden in den Namensraum
#  XP geladen (XP::Interpreter) - konfliktfrei zur Engine-Klasse Interpreter
#  (Manifest ENGINE_CLASSES). XP::Interpreter ist die echte RGSS-Befehls-
#  ausführung: er arbeitet RPG::EventCommand-Listen (code/indent/parameters)
#  über die B-1-$game_*-Objekte ab (Schalter/Variablen/Gold/Items/Verzweigungen/
#  Schleifen/Marken/gemeinsame Events/Warten ...).
#
#  Die Engine-Seite (interpreter.rb) wird zur dünnen Brücke: sie übersetzt
#  ihre JSON-Befehle über XPCommandBridge nach RGSS und lässt sie von
#  XP::Interpreter ausführen (siehe xp_command_bridge.rb).
#
#  Kopflos testbar: ruby -I game/engine tools/xp_interpreter_test.rb
# ============================================================================

module XPBoot
  # Interpreter 1-7 (063-069) - die RGSS-Befehlsausführung.
  INTERPRETER_SCRIPTS = (63..69).to_a.freeze

  @interpreter_loaded = false

  module_function

  def interpreter_loaded? = @interpreter_loaded

  # Lädt die Interpreter-Teile in den XP-Namensraum. Idempotent. Die B-1-
  # Game_*-Klassen müssen nicht geladen sein (der Interpreter referenziert
  # sie erst zur Laufzeit über die $game_*-Globalen).
  def load_interpreter!(root = Rune::ROOT)
    return true if @interpreter_loaded

    quellen = interpreter_sources(root)
    return false if quellen.empty?

    Object.const_set(:XP, Module.new) unless Object.const_defined?(:XP)
    quellen.each { |name, code| XP.module_eval(code, name, 1) }
    @interpreter_loaded = true
    Rune::Log.info('XP-Boot: Interpreter 063-069 als XP::Interpreter geladen (B-2)') if defined?(Rune::Log)
    true
  end

  # Quelle wie bei den Game_*-Skripten: scripts.json (F11/gepackt) hat
  # Vorrang vor XP-Defaultscript/ (Repo). Leer = keine vollständige Quelle.
  def interpreter_sources(root)
    aus_json = interpreter_aus_scripts_json
    return aus_json if aus_json.size == INTERPRETER_SCRIPTS.size

    aus_dir = INTERPRETER_SCRIPTS.filter_map do |n|
      datei = Dir[File.join(root, DIR_NAME, format('%03d', n) + ' - *.rb')].first
      next unless datei

      [File.basename(datei), File.read(datei, encoding: 'UTF-8')]
    end
    return aus_dir if aus_dir.size == INTERPRETER_SCRIPTS.size

    []
  end

  def interpreter_aus_scripts_json
    return [] unless defined?(::Database) && ::Database.respond_to?(:root)

    pfad = File.join(::Database.root.to_s, 'scripts.json')
    return [] unless File.exist?(pfad)

    doc = JSON.parse(File.read(pfad, encoding: 'UTF-8'))
    liste = doc.is_a?(Array) ? doc : (doc['scripts'] || [])
    nach_nummer = {}
    liste.each do |h|
      next unless h.is_a?(Hash) && h.key?('xp_default')

      n = h['xp_default'].to_s.to_i
      nach_nummer[n] = [h['name'].to_s, h['code'].to_s] if INTERPRETER_SCRIPTS.include?(n)
    end
    INTERPRETER_SCRIPTS.filter_map { |n| nach_nummer[n] }
  rescue StandardError
    []
  end
end