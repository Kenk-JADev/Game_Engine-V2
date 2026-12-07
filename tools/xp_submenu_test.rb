#encoding: utf-8
# ============================================================================
#  Kopfloser Test: die XP-Untermenüs am Fenster (Equip/Status/Shop-Status).
#
#  Die Helden-API allein reicht nicht - geprüft wird hier, was die Fenster
#  WIRKLICH zeichnen. Dazu wird Bitmap#draw_text mitgelesen (TextRecorder).
#  Gefundene und behobene Lücken:
#
#    * $data_* nahm nur Integer-Indizes. XP indiziert so, Rune3D (und Projekt-
#      Code im Script-Editor) nennt String-IDs -> DataArray kann beides.
#    * RPG::Armor#kind kam als String "armor" durch; XP erwartet den Platz
#      0..3. Window_EquipItem fand darum nie eine Rüstung.
#    * weapon_set/armor_set der Klassen waren leer -> die Ausrüstungsliste
#      blieb leer. Sie werden aus classes[].weapons/armors gefüllt; eine leere
#      Liste schränkt in Rune3D nicht ein und meint hier "alle".
#    * $game_party.item_number/weapon_number/armor_number bekamen XP-Indizes,
#      suchten aber String-IDs -> immer 0. Die Grenze wird jetzt übersetzt.
#    * weapon_id/armorN_id lieferten String-IDs; XP braucht Indizes und vier
#      nach kind getrennte Rüstungsplätze.
#
#     ruby -I game/engine tools/xp_submenu_test.rb
#  Exit-Code 0 = alles grün.
# ============================================================================
module Rune
  ROOT = File.expand_path('..', __dir__)
  module Log
    def self.info(_m) = nil
    def self.warn(_m) = nil
    def self.error(_m) = nil
  end
end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
%w[data state issues party shop name_input combat operands weather fade interpreter
   scripts rgss xp_boot xp_manifest xp_interpreter xp_command_bridge xp_scenes
   xp_menu_bridge graphics rgss_font].each { |m| require m }

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError, ScriptError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

RGSS.setup
# Wie boot.rb: erst die Bruecke, dann die Szenen. Ohne install! pruefte der
# Test die rohe XP-Klasse, die eine SaveN.rxdata liest (in CI liegt eine
# kaputte Save1.rxdata im Wurzelverzeichnis -> EOFError). Getestet werden soll
# aber der Laufzeitweg mit Bruecke.
XPMenuBridge.install!
Database.reset!
Party.setup(Database.database)
RGSS.load_data_globals

# Was die Fenster zeichnen: draw_text mitschreiben, ohne die XP-Originale zu
# verändern (prepend nur am Bitmap, die Fenster bleiben unangetastet).
TEXTE = []
module TextRecorder
  def draw_text(*args)
    TEXTE << (args[0].is_a?(Rect) ? args[1] : args[4]).to_s
    super
  end
end
Bitmap.prepend(TextRecorder)

def gezeichnet
  TEXTE.clear
  fenster = yield
  fenster.refresh if fenster.respond_to?(:refresh)
  TEXTE.dup
end

HELD = $game_party.actors.first
WAFFE = $data_weapons.compact.first
RUESTUNG = $data_armors.compact.first
ITEM = $data_items.compact.first
WAFFE_KEY = RGSS.data_key(:weapons, WAFFE.id)
RUESTUNG_KEY = RGSS.data_key(:armors, RUESTUNG.id)

puts '== XP-Sicht der Daten: Index und String-ID =='
check('$data_* nimmt den XP-Index') { $data_weapons[WAFFE.id].equal?(WAFFE) }
check('$data_* nimmt die Rune3D-String-ID (Projekt-Code im Script-Editor)') do
  $data_weapons[WAFFE_KEY].equal?(WAFFE) && $data_items[ITEM.id.to_s] != nil
end
check('$data_classes nimmt den Klassen-Namen des Helden (String)') do
  $data_classes[HELD.class_id].is_a?(RPG::Class)
end
check('unbekannter Schlüssel liefert nil statt einer Ausnahme') do
  $data_weapons['gibtsnicht'].nil?
end
check('Index 0 bleibt wie in XP nil') { $data_weapons[0].nil? }
check('RPG::Armor#kind ist der Platz (body -> 2), nicht der String "armor"') do
  RUESTUNG.kind == 2
end
check('RPG::Armor#mdef ist übersetzt (Window_ShopStatus liest es)') do
  RUESTUNG.respond_to?(:mdef) && RUESTUNG.mdef.is_a?(Integer)
end
check('weapon_set/armor_set sind Integer-Indizes der erlaubten Ausrüstung') do
  klasse = $data_classes[HELD.class_id]
  klasse.weapon_set.include?(WAFFE.id) && klasse.armor_set.include?(RUESTUNG.id)
end

puts '== Klassen-Einschränkung: eine Quelle =='
# Eigene kleine Datenbank: eine Klasse erlaubt nur die Waffe, nicht die Rüstung.
ENG_DB = {
  'classes' => [{ 'id' => 'nur_waffe', 'name' => 'NurWaffe',
                  'weapons' => ['klinge'], 'armors' => [] }],
  'weapons' => [{ 'id' => 'klinge', 'name' => 'Klinge', 'atk' => 5, 'price' => 10 },
                { 'id' => 'axt', 'name' => 'Axt', 'atk' => 9, 'price' => 20 }],
  'armors' => [{ 'id' => 'panzer', 'name' => 'Panzer', 'slot' => 'body', 'def' => 4 }],
  'actors' => [{ 'id' => 'h', 'name' => 'H', 'class' => 'nur_waffe', 'level' => 1 }]
}.freeze
eng = RPG.from_database(ENG_DB, {})
check('gepflegte Waffenliste schränkt ein (nur Klinge, nicht Axt)') do
  eng[:data][:classes][1].weapon_set == [1]
end
check('leere Rüstungsliste schränkt nicht ein (Rune3D: alle erlaubt)') do
  eng[:data][:classes][1].armor_set == [1]
end
check('equippable? folgt der Klassen-Einschränkung (eine Quelle: Party)') do
  held = Party::Actor.new(id: 'h', name: 'H', klass: 'NurWaffe', class_id: 'nur_waffe',
                          level: 1, max_hp: 10, max_mp: 0, hp: 10, mp: 0,
                          atk: 1, def: 1, spi: 1, agi: 1, exp: 0)
  # Nur die Datenquelle kurz umbiegen und sauber zurückstellen - die echte
  # Datenbank bleibt für alle anderen Checks unangetastet.
  alt_klasse = Party.method(:class_def)
  alt_defi = Party.method(:equipment_def)
  Party.define_singleton_method(:class_def) { |_id| ENG_DB['classes'][0] }
  Party.define_singleton_method(:equipment_def) do |kind, id|
    liste = ENG_DB[kind.to_s] || []
    # Wie der Adapter: Integer ist der XP-Index, String die Rune3D-ID.
    id.is_a?(Integer) ? liste[id - 1] : liste.find { |h| h['id'].to_s == id.to_s }
  end
  begin
    held.equippable?(eng[:data][:weapons][1]) == true &&
      held.equippable?(eng[:data][:weapons][2]) == false
  ensure
    Party.define_singleton_method(:class_def, alt_klasse)
    Party.define_singleton_method(:equipment_def, alt_defi)
  end
end

puts '== Ausrüstung in XP-Sicht: Indizes und vier Rüstungsplätze =='
check('weapon_id ist der XP-Index, der Platz hält die String-ID') do
  HELD.equip(0, WAFFE.id)
  HELD.weapon_id == WAFFE.id && HELD.equipment['weapon'] == WAFFE_KEY
end
check('equip nimmt auch die Rune3D-String-ID') do
  HELD.equip(0, WAFFE_KEY) && HELD.weapon_id == WAFFE.id
end
check('Rüstung steht auf dem Platz ihres kind (body -> armor3_id)') do
  HELD.equip(RUESTUNG.kind + 1, RUESTUNG.id)
  HELD.armor3_id == RUESTUNG.id && HELD.armor1_id.zero? && HELD.armor2_id.zero? &&
    HELD.armor4_id.zero?
end
check('equip(0, 0) zieht die Waffe aus') do
  HELD.equip(0, 0) && HELD.weapon_id.zero? && HELD.equipment['weapon'].nil?
end
HELD.equip(0, WAFFE.id)

puts '== Bestand über die XP-Grenze (Integer-Index -> String-ID) =='
Party.change_equipment_stock('weapons', WAFFE_KEY, 2, operation: 'add')
Party.change_equipment_stock('armors', RUESTUNG_KEY, 1, operation: 'add')
check('weapon_number(XP-Index) zählt den echten Bestand') do
  $game_party.weapon_number(WAFFE.id) == 2
end
check('armor_number(XP-Index) zählt den echten Bestand') do
  $game_party.armor_number(RUESTUNG.id) == 1
end
check('item_number(XP-Index) zählt den echten Bestand') do
  key = RGSS.data_key(:items, ITEM.id)
  vorher = Party.item_count(key)
  Party.add_item(key, 3)
  $game_party.item_number(ITEM.id) == vorher + 3
end
check('gain_weapon/lose_weapon mit XP-Index treffen dieselbe Sammlung') do
  $game_party.gain_weapon(WAFFE.id, 1)
  ok = Party.equipment_count('weapons', WAFFE_KEY) == 3
  $game_party.lose_weapon(WAFFE.id, 1)
  ok && Party.equipment_count('weapons', WAFFE_KEY) == 2
end
check('gain_armor/lose_armor mit XP-Index treffen dieselbe Sammlung') do
  $game_party.gain_armor(RUESTUNG.id, 1)
  ok = Party.equipment_count('armors', RUESTUNG_KEY) == 2
  $game_party.lose_armor(RUESTUNG.id, 1)
  ok && Party.equipment_count('armors', RUESTUNG_KEY) == 1
end
check('String-IDs gehen weiter unverändert durch (Engine/Projekt-Code)') do
  $game_party.weapon_number(WAFFE_KEY) == 2
end

puts '== Die Fenster zeichnen wirklich etwas =='
check('Window_Status zeigt Name, Klasse und Ausrüstung') do
  texte = gezeichnet { XP::Window_Status.new(HELD) }
  texte.include?(HELD.name) && texte.include?(WAFFE.name) && texte.include?(RUESTUNG.name)
end
check('Window_EquipLeft rechnet die Rüstung in PDEF ein') do
  texte = gezeichnet { XP::Window_EquipLeft.new(HELD) }
  texte.include?('PDEF') && texte.include?(HELD.pdef.to_s) && HELD.pdef.positive?
end
check('Window_EquipRight nennt die Stücke auf ihren Plätzen') do
  texte = gezeichnet { XP::Window_EquipRight.new(HELD) }
  texte.include?(WAFFE.name) && texte.include?(RUESTUNG.name)
end
check('Window_EquipItem listet die vorhandene Waffe mit Bestand') do
  texte = gezeichnet { XP::Window_EquipItem.new(HELD, 0) }
  texte.include?(WAFFE.name) && texte.include?('2')
end
check('Window_EquipItem listet die Rüstung auf dem Körperplatz') do
  texte = gezeichnet { XP::Window_EquipItem.new(HELD, RUESTUNG.kind + 1) }
  texte.include?(RUESTUNG.name)
end
check('Window_EquipItem bleibt leer, wo nichts passt (Schildplatz)') do
  gezeichnet { XP::Window_EquipItem.new(HELD, 1) }.empty?
end
check('Window_ShopStatus zeigt den Besitz eines Items') do
  besitz = Party.item_count(RGSS.data_key(:items, ITEM.id))
  texte = gezeichnet { w = XP::Window_ShopStatus.new; w.item = ITEM; w }
  besitz.positive? && texte.include?(besitz.to_s)
end
check('Window_ShopStatus vergleicht die Ausrüstung je Held (Waffe)') do
  texte = gezeichnet { w = XP::Window_ShopStatus.new; w.item = WAFFE; w }
  texte.include?(HELD.name) && texte.include?('2')
end
check('Window_ShopStatus vergleicht die Ausrüstung je Held (Rüstung)') do
  texte = gezeichnet { w = XP::Window_ShopStatus.new; w.item = RUESTUNG; w }
  texte.include?(HELD.name) && texte.include?('1')
end
check('Window_MenuStatus und Window_SkillStatus laufen ohne Fehler') do
  !gezeichnet { XP::Window_MenuStatus.new }.empty? &&
    !gezeichnet { XP::Window_SkillStatus.new(HELD) }.empty?
end

puts '== Die übrigen Menüfenster laufen mit echtem Bestand =='
check('Window_Item listet Items mit Bestand (ID-Grenze übersetzt)') do
  texte = gezeichnet { XP::Window_Item.new }
  texte.include?(ITEM.name) &&
    texte.include?(Party.item_count(RGSS.data_key(:items, ITEM.id)).to_s)
end
check('Window_Skill listet die Fertigkeiten des Helden') do
  !gezeichnet { XP::Window_Skill.new(HELD) }.empty?
end
check('Window_PlayTime/Gold/Steps zeichnen ihre Werte') do
  !gezeichnet { XP::Window_PlayTime.new }.empty? &&
    gezeichnet { XP::Window_Gold.new }.include?(Party.gold.to_s) &&
    !gezeichnet { XP::Window_Steps.new }.empty?
end
check('Window_SaveFile und Window_BattleStatus laufen ohne Fehler') do
  # B-6: das Fenster liest KEINE Marshal-Datei mehr (das warf in CI
  # EOFError, weil dort keine SaveN.rxdata liegt) - es zeigt den Projekt-Slot.
  !gezeichnet { XP::Window_SaveFile.new(0, 'saves/Save01.rxdata') }.empty? &&
    !gezeichnet { XP::Window_BattleStatus.new }.empty?
end
check('Window_SaveFile ueberlebt eine fehlende/defekte Altdatiei') do
  # Alte XP-Projekte koennen eine kaputte Save1.rxdata mitbringen; ein
  # unlesbarer Slot darf das Fenster nicht abstuerzen lassen.
  gezeichnet { XP::Window_SaveFile.new(1, 'Save1.rxdata') }
  true
end

puts '== Laden mit Waffen/Rüstungen über die XP-Szene =='
check('XP-Warenliste behält den Warentyp (1 Waffe, 2 Rüstung)') do
  waren = XPDialogBridge.waren_aus_xp([[1, WAFFE.id, 0, 0], [2, RUESTUNG.id, 1, 55]])
  waren == [{ 'item' => WAFFE_KEY, 'kind' => 'weapon' },
            { 'item' => RUESTUNG_KEY, 'kind' => 'armor', 'price' => 55 }]
end
check('XP::Scene_Shop öffnet den Laden mit Waffe und Rüstung') do
  $game_temp.shop_goods = [[1, WAFFE.id, 0, 0], [2, RUESTUNG.id, 1, 55]]
  XPDialogBridge.laden
  ok = Shop.active? && Shop.waren.map { |w| w[:typ] } == %i[weapon armor] &&
       Shop.kaufpreis(RUESTUNG_KEY, typ: :armor) == 55
  Shop.close
  ok
end

puts "XP-SUBMENU: #{$fail} Fehler"
exit($fail.zero? ? 0 : 1)