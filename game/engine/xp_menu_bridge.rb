#encoding: utf-8
# ============================================================================
#  Ingame in 100 % RGSS - Menü, Speichern und Laden aus den XP-Defaultscripts.
#
#  Bisher kam das Spielmenü aus game/main.rb (`Game.menu_items`, eigene
#  Zeichnung) und Speichern/Laden aus Project/Game.save_game (JSON-Slots).
#  Jetzt läuft beides über die XP-Klassen:
#
#    Input::B in XP::Scene_Map -> $game_temp.menu_calling -> call_menu
#                              -> XP::Scene_Menu (072) mit Window_* (031-060)
#    Menüpunkt "Speichern"    -> XP::Scene_Save (078) -> Game_FileSystem
#    Menüpunkt "Laden"        -> XP::Scene_Load (079) -> Game_FileSystem
#    Menüpunkt "Spiel beenden"-> XP::Scene_End (080)
#
#  Was bewusst Engine bleibt (eine Wahrheit für den Spielstand):
#    * Das FORMAT. XP schreibt Marshal-Dateien (Save1.rxdata); Rune3D-Spiel-
#      stände sind JSON im Projektordner - lesbar, versionsfest, im Editor
#      prüfbar. Game_FileSystem bildet XPs Dateisystem-Klasse auf genau diese
#      Slots ab; alte Stände bleiben gültig.
#    * Der INHALT des Stands (Karte, Position, Party, Schalter/Variablen,
#      Bilder). Die XP-Fenster zeigen nur Nummer, Karte und Spielzeit.
#
#  Ohne XP-Quelle bleibt der Engine-Weg (Scene_Menu aus scene_menu.rb und die
#  Project-Slots). Projekt-Code, der XP::Scene_Menu & Co. überschreibt,
#  gewinnt wie in XP - install! läuft davor.
#
#  Kopflos testbar: ruby -I game/engine tools/rgss_ingame_test.rb
# ============================================================================

# ============================================================================
#  Game_FileSystem (XP 077-079): die Dateisystem-Klasse der Speicher-Szenen,
#  belegt mit den echten Rune3D-Projekt-Slots.
# ============================================================================
class Game_FileSystem
  MAX_SLOTS = 4   # XP hat vier Dateien; die Engine-Slots 1..3 bleiben gültig.

  class << self
    def projekt = defined?($project_name) ? $project_name : nil

    # nil = leer. Sonst derselbe Info-Hash wie Project.save_info (map/time/slot).
    def save_info(slot)
      return nil unless defined?(::Project) && ::Project.respond_to?(:save_info)
      return nil if projekt.nil?

      ::Project.save_info(projekt, slot.to_i)
    rescue StandardError
      nil
    end

    def save_exist?(slot) = !save_info(slot).nil?

    # Speichern über den bestehenden Engine-Weg: dieselben Daten, dasselbe
    # Format, derselbe Editor-Playtest und dieselbe Vorschau.
    def save_game(slot)
      return false unless defined?(::Game) && ::Game.respond_to?(:save_game)

      ok = ::Game.save_game(slot.to_i)
      Rune::Log.info("Spielstand #{slot} gespeichert") if ok
      ok ? true : false
    rescue StandardError => e
      Rune::Log.error("Speichern Slot #{slot}: #{e.class}: #{e.message}")
      false
    end

    # Laden: die Engine baut Karte und Spieler auf; danach gehört der Frame der
    # Karte (XP 079 setzt Scene_Map).
    def load_game(slot)
      return false unless defined?(::Game) && ::Game.respond_to?(:load_game)
      return false unless save_exist?(slot)

      ok = ::Game.load_game(slot.to_i)
      return false unless ok

      $scene = ::XP::Scene_Map.new if defined?(::XP) && ::XP.const_defined?(:Scene_Map)
      true
    rescue StandardError => e
      Rune::Log.error("Laden Slot #{slot}: #{e.class}: #{e.message}")
      false
    end

    # Titelzeile für ein Fenster (ohne XP-Marshal-Daten).
    def slot_label(slot)
      info = save_info(slot)
      return "Datei#{slot.to_i + 1}" unless info

      "Datei#{slot.to_i + 1}  #{info['map']}  #{info['time']}".strip
    end
  end
end

# ============================================================================
#  XP-Fenster benennen ihre Dateien "SaveN.rxdata"; die Nummer bleibt, die
#  Datei nicht. Dieser Helfer liest den Slot aus dem Namen.
# ============================================================================
module XPSlot
  def slot_index(filename)
    m = filename.to_s.match(/(\d+)/)
    m ? m[1].to_i - 1 : -1
  end

  # XP-Klasse aus dem XP-Namensraum; nil, wenn die Quelle fehlt (dann bleibt
  # der Engine-Bildschirm zuständig).
  def xp_szene(name, *args)
    return nil unless defined?(::XP) && ::XP.const_defined?(name)

    ::XP.const_get(name).new(*args)
  rescue StandardError => e
    Rune::Log.error("XP-Szene #{name}: #{e.class}: #{e.message}")
    nil
  end
end

# ============================================================================
#  Scene_Title (070): "Fortsetzen" haengt in XP 070 an
#  `FileTest.exist?("SaveN.rxdata")` (Zeile 49). Liegt eine alte/kaputte
#  Save1.rxdata im Spielordner, ist der Eintrag aktiv, Enter oeffnet
#  Scene_Load - und das Marshal-Laden stirbt beim ersten Frame, noch vor der
#  Karte. In Rune3D ist der Spielstand ein Projekt-Slot, keine Datei; darum
#  beantwortet "gibt es diese Datei?" waehrend Scene_Title#main der Slot.
#
#  Der Haken gilt NUR in diesem Block (Flag), nicht global: alles andere im
#  Spiel sieht weiter das echte Dateisystem.
# ============================================================================
module XPSaveFileProbe
  def exist?(path)
    if XPMenuBridge.save_probe_active? && path.to_s =~ /\ASave(\d+)\.rxdata\z/i
      slot = (Regexp.last_match(1).to_i - 1)
      return ::Game_FileSystem.save_exist?(slot) if defined?(::Game_FileSystem)
      return false
    end
    super
  end
end

module XPSceneTitleContinue
  # Waehrend XP 070 den Titel aufbaut, zaehlen Projekt-Slots statt Dateien.
  # Damit stimmen Aktivierung des Eintrags, Cursor und graue Beschriftung.
  def main
    XPMenuBridge.save_probe { super }
  end
end

# ============================================================================
#  Scene_Save (078): statt Marshal in "Save1.rxdata" der Engine-Spielstand.
#  Fenster, Cursor, Sounds und Abbruch bleiben der XP-Code aus 077/078.
# ============================================================================
module XPSceneSave
  def on_decision(filename)
    slot = slot_index(filename)
    return super if slot.negative? || !defined?(::Game_FileSystem)

    $game_system.se_play($data_system.save_se)
    ok = ::Game_FileSystem.save_game(slot)
    $game_system.se_play($data_system.buzzer_se) unless ok
    if $game_temp.save_calling
      $game_temp.save_calling = false
      # ACHTUNG Namensraum: in einem Top-Level-Modul ist Scene_Map die
      # ENGINE-Szene. XP meint XP::Scene_Map/XPScene_Menu - darum explizit.
      $scene = xp_szene(:Scene_Map) || $scene
      return
    end
    $scene = xp_szene(:Scene_Menu) || $scene
  end

  # Es gibt keine Marshal-Dateien: "belegt" kommt aus dem Projekt.
  def file_exist?(filename)
    slot = slot_index(filename)
    return false if slot.negative?

    defined?(::Game_FileSystem) && ::Game_FileSystem.save_exist?(slot)
  end
end

# ============================================================================
#  Scene_Load (079): laden über die Engine, danach Karte + Musik wie XP.
# ============================================================================
module XPSceneLoad
  def on_decision(filename)
    slot = slot_index(filename)
    return super if slot.negative? || !defined?(::Game_FileSystem)

    unless ::Game_FileSystem.save_exist?(slot)
      $game_system.se_play($data_system.buzzer_se)
      return
    end
    $game_system.se_play($data_system.load_se)
    return unless ::Game_FileSystem.load_game(slot)

    $game_system.bgm_play($game_system.playing_bgm)
    $game_system.bgs_play($game_system.playing_bgs)
    $game_map.update if $game_map.respond_to?(:update)
  end

  def file_exist?(filename)
    slot = slot_index(filename)
    return false if slot.negative?

    defined?(::Game_FileSystem) && ::Game_FileSystem.save_exist?(slot)
  end
end

# ============================================================================
#  Window_SaveFile (045): XP liest im Konstruktor die echten SaveN.rxdata
#  (Marshal) - ohne solche Dateien blieben alle vier Fenster leer, obwohl
#  Spielstände im Projekt liegen. Hier wird nur die ANZEIGE ersetzt:
#  Existenz, Karte und Spielzeit kommen aus Game_FileSystem.
#
#  Die Zeilenformatierung liegt als reine Funktion daneben (kopflos testbar);
#  refresh zeichnet sie mit denselben Aufrufen wie XP (draw_text, align 2).
# ============================================================================
module XPSaveSlotText
  module_function

  # [Titel, rechts: Spielzeit, rechts: Datum] - wie XP 045, nur aus dem Slot.
  def zeilen(info, index)
    titel = "Datei#{index.to_i + 1}"
    return [titel] unless info

    [titel, zeit_text(info['time']), info['saved'].to_s[0, 16]]
  end

  def zeit_text(sekunden)
    gesamt = sekunden.to_f.to_i
    format('%02d:%02d:%02d', gesamt / 3600, gesamt / 60 % 60, gesamt % 60)
  end
end

module XPSaveFileWindow
  # XP 045 liest im Konstruktor `Save<N>.rxdata` per Marshal.load. In einem
  # Rune3D-Projekt gibt es solche Dateien nicht (oder nur eine kaputte alte):
  # `super` würde also eine EOFError/TypeError werfen und den Ladebildschirm
  # mitreißen. Darum wird das Fenster hier selbst gebaut - mit denselben
  # Maßen und Feldern wie XP 045, aber ohne Datei. Das übernimmt der
  # Initialisierer der direkten Oberklasse (bei XP: Window_Base); einen
  # fremden Aufbau erkennen wir am fehlenden Window_Base und fallen auf den
  # XP-Weg zurück.
  def initialize(file_index, filename)
    basis = if defined?(::XP::Window_Base) && self.class.superclass <= ::XP::Window_Base
              self.class.superclass.instance_method(:initialize)
            end
    return super unless basis && defined?(::Bitmap)

    basis.bind(self).call(0, 64 + (file_index.to_i % 4) * 104, 640, 104)
    self.contents = ::Bitmap.new(width - 32, height - 32)
    @file_index = file_index
    @filename = filename
    @time_stamp = Time.at(0)
    @engine_info = defined?(::Game_FileSystem) ? ::Game_FileSystem.save_info(file_index) : nil
    @file_exist = !@engine_info.nil?
    @selected = false
    refresh
  rescue StandardError => e
    Rune::Log.warn("Speicherfenster #{file_index}: #{e.class}: #{e.message}")
    @engine_info = nil
    @file_exist = false
  end

  # XP zeichnet "File1" plus Zeit/Datum; ohne Marshal-Daten zeichnen wir
  # dieselben drei Zeilen aus dem Slot.
  def refresh
    return super unless defined?(XPSaveSlotText) && instance_variable_defined?(:@engine_info)

    self.contents.clear
    zeilen = XPSaveSlotText.zeilen(@engine_info, @file_index)
    self.contents.font.color = normal_color
    self.contents.draw_text(4, 0, 600, 32, zeilen[0])
    @name_width = contents.text_size(zeilen[0]).width
    return if zeilen.size < 3

    self.contents.font.color = normal_color
    self.contents.draw_text(4, 8, 600, 32, zeilen[1], 2)
    self.contents.draw_text(4, 40, 600, 32, zeilen[2], 2)
  end
end

# ============================================================================
#  Scene_End (080): "Zum Titel"/"Beenden" über den Engine-Abbau (Karte,
#  Projektzustand), Fenster und Bestätigung bleiben XP.
# ============================================================================
module XPSceneEnd
  def command_to_title
    if defined?(::Game) && ::Game.respond_to?(:to_title!)
      ::Game.to_title!
      return
    end
    super
  end
end

# ============================================================================
#  Installation nach den Defaults, vor den Projekt-Scripts.
# ============================================================================
module XPMenuBridge
  module_function

  # Flag fuer die SaveN.rxdata-Probe in Scene_Title (XPSaveFileProbe).
  def save_probe_active? = @save_probe == true

  # Fuehrt einen Block aus, in dem "gibt es SaveN.rxdata?" den Projekt-Slot
  # meint. Sicher verschachtelt: der aeussere Zustand wird wiederhergestellt.
  def save_probe
    vorher = @save_probe
    @save_probe = true
    yield
  ensure
    @save_probe = vorher
  end

  def install!
    return false unless defined?(::XP) && defined?(::Game_FileSystem)

    if ::XP.const_defined?(:Scene_Save)
      ::XP::Scene_Save.prepend(XPSlot) unless ::XP::Scene_Save.ancestors.include?(XPSlot)
      ::XP::Scene_Save.prepend(XPSceneSave) unless ::XP::Scene_Save.ancestors.include?(XPSceneSave)
    end
    if ::XP.const_defined?(:Scene_Load)
      ::XP::Scene_Load.prepend(XPSlot) unless ::XP::Scene_Load.ancestors.include?(XPSlot)
      ::XP::Scene_Load.prepend(XPSceneLoad) unless ::XP::Scene_Load.ancestors.include?(XPSceneLoad)
    end
    if ::XP.const_defined?(:Scene_End) && !::XP::Scene_End.ancestors.include?(XPSceneEnd)
      ::XP::Scene_End.prepend(XPSceneEnd)
    end
    if ::XP.const_defined?(:Window_SaveFile) && !::XP::Window_SaveFile.ancestors.include?(XPSaveFileWindow)
      ::XP::Window_SaveFile.prepend(XPSaveFileWindow)
    end
    if ::XP.const_defined?(:Scene_Title) && !::XP::Scene_Title.ancestors.include?(XPSceneTitleContinue)
      ::XP::Scene_Title.prepend(XPSceneTitleContinue)
    end
    # Die Probe haengt an FileTest - nur einmal und nur, wenn es die Klasse gibt.
    if defined?(::FileTest) && !::FileTest.singleton_class.ancestors.include?(XPSaveFileProbe)
      ::FileTest.singleton_class.prepend(XPSaveFileProbe)
    end
    true
  end
end
