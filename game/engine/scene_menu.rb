#encoding: utf-8
# ============================================================================
#  Scene_Menu (A5, XP 040-044) - Hauptmenü als eigenständige Szene.
#
#  XP merkt sich den letzten Menüpunkt in der Klassenvariable @@menu_index;
#  beim nächsten Öffnen steht der Cursor wieder dort. Rune3D übernimmt das
#  hier UND im Schnellmenü (Esc) aus main.rb - beide teilen sich denselben
#  Speicher, damit sich das Verhalten nicht unterscheidet.
#
#  Die Szene ist der skript-überschreibbare Weg ins Menü: ein Projekt-Skript
#  kann `Scene_Menu` ersetzen oder `$scene = Scene_Menu.new` setzen. Das
#  eingebaute Esc-Menü bleibt als schneller Zugang erhalten.
# ============================================================================

class Scene_Menu < Scene_Selectable
  # XP: @@menu_index - gemerkter Menüpunkt über Szenenwechsel hinweg.
  @@menu_index = 0

  def self.menu_index
    @@menu_index
  end

  def self.menu_index=(wert)
    @@menu_index = [[wert.to_i, 0].max, 31].min
  end

  # Befehle des Menüs. `Scene_End`/`Scene_Debug` kommen mit A5 dazu; fehlen
  # sie (altes Skriptpaket), entfallen die Punkte statt zu crashen.
  def self.befehle
    liste = [
      { 'label' => 'Gegenstand', 'szene' => 'Scene_Item' },
      { 'label' => 'Fertigkeit', 'szene' => 'Scene_Skill' },
      { 'label' => 'Ausrüstung', 'szene' => 'Scene_Equip' },
      { 'label' => 'Status', 'szene' => 'Scene_Status' },
      { 'label' => 'Speichern', 'szene' => 'Scene_File', 'modus' => :save }
    ]
    liste << { 'label' => 'Debug', 'szene' => 'Scene_Debug' } if defined?(Scene_Debug)
    liste << { 'label' => 'Beenden', 'szene' => 'Scene_End' } if defined?(Scene_End)
    liste
  end

  def initialize(rueckkehr: nil)
    super
    @index = self.class.menu_index
    cursor_klemmen!
  end

  def titel = 'Menü'

  def liste = self.class.befehle

  def listen_texte
    liste.map { |b| b['label'].to_s }
  end

  # Der Cursor wird bei jeder Bewegung gemerkt (XP: @@menu_index = @index).
  def cursor_bewegen
    super
    self.class.menu_index = @index
  end

  def bestaetigen
    befahl = liste[@index]
    return ablehnen if befahl.nil?

    self.class.menu_index = @index
    klasse = befahl['szene'].to_s
    unless Object.const_defined?(klasse)
      @meldung = "#{befahl['label']} ist nicht verfügbar"
      return ablehnen
    end

    ziel = Object.const_get(klasse)
    klick(0.7)
    # Scene_File kennt einen Modus (save/load); die anderen nicht.
    $scene = if befahl['modus'] && ziel.instance_method(:initialize).arity != 0
               ziel.new(modus: befahl['modus'], rueckkehr: self)
             else
               ziel.new(rueckkehr: self)
             end
  rescue StandardError => e
    @meldung = "#{befahl['label']}: #{e.class}"
    Rune::Log.warn("Scene_Menu: #{e.class}: #{e.message}") if defined?(Rune::Log)
    ablehnen
  end

  # Zurück ins Spiel: Cursor merken und die Welt wieder freigeben.
  def verlassen
    self.class.menu_index = @index
    super
  end

  def draw
    super
    return unless defined?(UI) && defined?(Party)

    # XP zeigt die Party unten rechts (Gold/HP/MP).
    w = Rune::Window.width
    h = Rune::Window.height
    UI.text(w - 260, 48, "Gold: #{Party.gold}", UI::TEXT, 18)
    Party.actors.each_with_index do |a, i|
      UI.text(w - 260, 84 + (i * 46), a.name.to_s, UI::TEXT, 16)
      UI.text(w - 260, 104 + (i * 46), "HP #{a.hp}/#{a.max_hp}  MP #{a.mp}/#{a.max_mp}",
              UI::TEXT_DIM, 14)
    end
    UI.text(w - 260, h - 32, '', UI::TEXT_DIM, 12)
  end
end
