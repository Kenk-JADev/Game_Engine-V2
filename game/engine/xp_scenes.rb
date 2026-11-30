#encoding: utf-8
# ============================================================================
#  XP-Szenen-Lader (ROADMAP A8 / Schritt B-3).
#
#  Die XP-Defaultscripts für den Spielablauf werden in den Namensraum XP
#  geladen (XP::Scene_Title, XP::Scene_Map, ...):
#    023-026  Sprite_Character/Battler/Picture/Timer
#    027-028  Spriteset_Map/Battle
#    029-062  Window_Base ... Window_DebugRight, Arrow_Base/Enemy/Actor
#    070-088  Scene_Title ... Scene_Debug
#
#  Sie bauen auf der RGSS-Grafik (S4/S7: Window/Bitmap/Sprite/Viewport/Font)
#  und den B-1-$game_*-Objekten auf. Die Engine-eigenen Szenen (scene_*.rb)
#  bleiben als 3D-Backend/Fallback erhalten; der Main-Fiber (089) treibt die
#  XP-Szenen, sobald sie geladen sind (siehe scripts.rb / XPSceneBridge).
#
#  Kopflos testbar: ruby -I game/engine tools/xp_scenes_test.rb
# ============================================================================

module XPBoot
  # Spielablauf: Sprites, Spritesets, Fenster, Pfeile und Szenen.
  SCENE_SCRIPTS = ((23..62).to_a + (70..88).to_a).freeze

  @scenes_loaded = false

  module_function

  def scenes_loaded? = @scenes_loaded

  # Lädt die Szenen-Teile in den XP-Namensraum. Idempotent. Die RGSS-Grafik
  # (Window/Bitmap/Sprite) muss vorhanden sein; die B-1-$game_*-Objekte werden
  # erst zur Laufzeit referenziert.
  def load_scenes!(root = Rune::ROOT)
    return true if @scenes_loaded
    return false unless defined?(::Window) && defined?(::Bitmap)

    quellen = scene_sources(root)
    return false if quellen.empty?

    Object.const_set(:XP, Module.new) unless Object.const_defined?(:XP)
    quellen.each { |name, code| XP.module_eval(code, name, 1) }
    @scenes_loaded = true
    Rune::Log.info('XP-Boot: Szenen 023-062 + 070-088 als XP::Scene_* geladen (B-3)') if defined?(Rune::Log)
    true
  end

  # Quelle wie bei den Game_*-Skripten: scripts.json (F11/gepackt) hat
  # Vorrang vor XP-Defaultscript/ (Repo). Leer = keine vollständige Quelle.
  def scene_sources(root)
    aus_json = scenes_aus_scripts_json
    return aus_json if aus_json.size == SCENE_SCRIPTS.size

    aus_dir = SCENE_SCRIPTS.filter_map do |n|
      datei = Dir[File.join(root, DIR_NAME, format('%03d', n) + ' - *.rb')].first
      next unless datei

      [File.basename(datei), File.read(datei, encoding: 'UTF-8')]
    end
    return aus_dir if aus_dir.size == SCENE_SCRIPTS.size

    []
  end

  def scenes_aus_scripts_json
    return [] unless defined?(::Database) && ::Database.respond_to?(:root)

    pfad = File.join(::Database.root.to_s, 'scripts.json')
    return [] unless File.exist?(pfad)

    doc = JSON.parse(File.read(pfad, encoding: 'UTF-8'))
    liste = doc.is_a?(Array) ? doc : (doc['scripts'] || [])
    nach_nummer = {}
    liste.each do |h|
      next unless h.is_a?(Hash) && h.key?('xp_default')

      n = h['xp_default'].to_s.to_i
      nach_nummer[n] = [h['name'].to_s, h['code'].to_s] if SCENE_SCRIPTS.include?(n)
    end
    SCENE_SCRIPTS.filter_map { |n| nach_nummer[n] }
  rescue StandardError
    []
  end
end

# ============================================================================
#  XPSceneBridge - dünne Brücke zwischen Engine-Szenenverwaltung und den
#  XP-Szenen. Der Main-Fiber (089) evaluiert im XP-Namensraum, damit
#  `$scene = Scene_Title.new` die XP-Szene trifft. Die Brücke stellt die
#  Szenenklassen bereit und weiß, ob der XP-Spielablauf aktiv ist.
# ============================================================================
module XPSceneBridge
  module_function

  # XP-Spielablauf aktiv: Szenen geladen und der Main-Fiber treibt sie.
  def active?
    XPBoot.scenes_loaded? && defined?(Scripts) &&
      Scripts.respond_to?(:main_active?) && Scripts.main_active?
  end

  def scenes_loaded? = XPBoot.scenes_loaded?

  # Eine XP-Szene beim Namen (XP::Scene_Title etc.), oder nil.
  def scene(name)
    return nil unless XPBoot.scenes_loaded?

    XP.const_get(name) if XP.const_defined?(name)
  end

  # Evaluiert 089 - Main im XP-Namensraum (Scene_Title -> XP::Scene_Title).
  # Ohne geladene Szenen wird der Code top-level evaluiert (Engine-Szenen).
  def eval_main(code, name = '089 - Main')
    if XPBoot.scenes_loaded?
      XP.module_eval(code, name, 1)
    else
      TOPLEVEL_BINDING.eval(code, name, 1)
    end
  end
end