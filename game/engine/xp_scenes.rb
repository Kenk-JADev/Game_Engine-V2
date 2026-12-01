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

# ============================================================================
#  XPBattleBridge - S8: die XP-Kampfszene auf den 3D-Kampf der Engine.
#
# Ownership (eine Seite verarbeitet, die andere liest nur):
#    * Die Engine simuliert und zeichnet den Kampf (Battle.update/Battle.draw,
#      A6-Mathematik, 3D). Es gibt genau EINEN Kampf.
#    * XP::Scene_Battle besitzt nur den Szenen-Lebenszyklus: Sie hält die Karte
#      an und kehrt danach zurück. Das Anhalten ist der XP-Mechanismus selbst -
#      Scene_Map#main endet mit `break if $scene != self`, der Szenenwechsel
#      beendet also die Kartenschleife (kein zusätzliches Pausen-Flag).
#    * 089 - Main (`$scene.main while $scene != nil`) ruft danach die Kampfszene
#      und nach dem Kampf die neue Karte auf, genau wie in XP.
#
#  Bewusste Abweichung (A10): kein 2D-Spriteset_Battle/Kampffenster - die
#  Kampfoberfläche ist die 3D-Ansicht der Engine.
#
#  Custom-Code: install! läuft direkt nach den Defaults (XPBoot.load!) und VOR
#  Scripts.run_startup. Ein Projekt, das Scene_Battle#main überschreibt oder
#  unterklasst, gewinnt damit wie in XP.
# ============================================================================
module XPBattleBridge
  # XP-Ergebniscodes für $game_temp.battle_proc (0 Sieg, 1 Flucht, 2 Niederlage).
  ERGEBNIS = { sieg: 0, flucht: 1, niederlage: 2 }.freeze

  module_function

  # Hängt die 3D-Anbindung an XP::Scene_Battle. Idempotent, nur nach dem Laden
  # der Szenen sinnvoll. Ohne XP::Scene_Battle passiert nichts (Fallback).
  def install!
    return false unless defined?(::XP) && ::XP.const_defined?(:Scene_Battle)

    ::XP::Scene_Battle.class_eval do
      def main
        XPBattleBridge.run(self)
      end
    end
    true
  end

  # Der Szenen-Lebenszyklus eines Kampfes. `szene` ist die XP::Scene_Battle.
  def run(szene)
    kampf_starten(szene)
    kampf_abwarten(szene)
    kampf_beenden(szene)
    true
  end

  # XP call_battle setzt nur die Flags ($game_temp.battle_troop_id) und wechselt
  # die Szene; den Kampf startet hier die Engine. Läuft er schon (die Engine hat
  # ihn über ein Event oder eine Begegnung gestartet), wird er nicht neu gesetzt.
  def kampf_starten(_szene)
    return false if !defined?(::Battle) || ::Battle.active?

    temp = $game_temp
    truppe = temp && temp.battle_troop_id
    return false if truppe.nil? || truppe.to_s.empty?

    ::Game.battle_start(truppe,
                        can_escape: temp.battle_can_escape != false,
                        can_lose: temp.battle_can_lose == true)
  end

  # Ein Frame pro Yield: die Engine fährt Battle.update in Game.update, diese
  # Schleife wartet nur. Ohne Main-Fiber kann Graphics.update nicht yielden -
  # dann sofort zurück, damit kopflose Aufrufe nicht hängen bleiben.
  def kampf_abwarten(szene)
    return false unless defined?(::Battle)

    while ::Battle.active? && $scene.equal?(szene)
      ::Graphics.update
      ::Input.update
      break unless defined?(::Scripts) && ::Scripts.respond_to?(:main_running?) &&
                   ::Scripts.main_running?
    end
    true
  end

  # Ergebnis zurückmelden (XP battle_proc) und zur Karte zurückkehren. Ein
  # anstehendes Gameover/Zum-Titel übernimmt die Engine im nächsten Frame
  # (process_temp_scene_change) - die Karte wird trotzdem gesetzt, damit
  # 089 - Main nicht dieselbe Kampfszene erneut aufruft.
  def kampf_beenden(szene)
    return false unless $scene.equal?(szene)

    ergebnis = defined?(::Battle) ? ::Battle.result : nil
    proc_nach_kampf(ergebnis)
    $scene = ::XP::Scene_Map.new if ::XP.const_defined?(:Scene_Map)
    true
  end

  # XP: `$game_temp.battle_proc.call(result)` nach dem Kampf (Event-Befehl
  # "Kampf verarbeiten"). Der Proc wird vor dem Aufruf gelöscht, damit ein
  # Fehler im Nutzercode ihn nicht ein zweites Mal auslöst.
  def proc_nach_kampf(ergebnis)
    temp = $game_temp
    return false unless temp && ergebnis

    code = ERGEBNIS[ergebnis]
    return false if code.nil?

    proc_obj = temp.battle_proc
    return false unless proc_obj.respond_to?(:call)

    temp.battle_proc = nil
    proc_obj.call(code)
    true
  end
end