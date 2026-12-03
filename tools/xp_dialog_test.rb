#encoding: utf-8
# ============================================================================
#  Kopfloser Test: Laden und Namenseingabe laufen über die XP-Defaultscripts.
#
#  XP trennt Befehl und Oberfläche: command_302/303 füllen nur Game_Temp,
#  Scene_Map#update ruft call_shop/call_name, Scene_Shop/Scene_Name bauen die
#  Fenster. Geprüft wird genau diese Kette:
#
#    * Der JSON-Befehl setzt die XP-Flags (nicht die Engine-Szene).
#    * Das Event wartet, solange das Ruf-Flag gesetzt ist - auch bevor die
#      Szene gewechselt hat (sonst liefe das Event zu früh weiter).
#    * XP::Scene_Shop/Scene_Name öffnen Shop/NameInput und gehen zurück zur
#      Karte; die Waren kommen in XP-Form an (Index, eigener/Datenbankpreis).
#    * Ohne XP-Quelle bleibt der Engine-Weg unverändert (Fallback).
#    * Custom-Code: ein Projekt-Override von Scene_Shop#main gewinnt.
#
#     ruby -I game/engine tools/xp_dialog_test.rb
#  Exit-Code 0 = alles grün.
# ============================================================================
require 'tmpdir'
require 'fileutils'
require 'json'

module Rune
  ROOT = File.expand_path('..', __dir__)
  module Log
    def self.info(_m) = nil
    def self.warn(_m) = nil
    def self.error(_m) = nil
  end
  module App
    BOXES = []
    def self.error_box(t, x) = (BOXES << [t, x])
  end
end

$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
%w[data state issues party shop name_input weather fade interpreter scripts rgss
   xp_boot xp_manifest xp_interpreter xp_command_bridge xp_scenes graphics
   rgss_font].each { |m| require m }

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

puts '== Laden/Namenseingabe über die XP-Defaultscripts =='
RGSS.setup
check('XPBoot hat die Dialog-Brücke installiert') do
  XPBoot.scenes_loaded? && XPDialogBridge.aktiv?
end
check('Game_Temp trägt shop_goods (XP 302)') do
  $game_temp.respond_to?(:shop_goods) && $game_temp.shop_goods == []
end

# Datenbank mit einem Item und einem Helden für die Übersetzung.
Database.reset!
Party.setup(Database.database)
RGSS.load_data_globals
item_id = (Database.database['items'] || []).first&.[]('id')
held_id = (Database.database['actors'] || []).first&.[]('id')
item_index = RGSS.data_id(:items, item_id)
held_index = RGSS.data_id(:actors, held_id)

check('Waren-Übersetzung: JSON -> XP-Format [typ, index, preisart, preis]') do
  inter = Interpreter.new
  ware = inter.send(:ware_als_xp, { 'item' => item_id, 'price' => 25 })
  ware == [0, item_index, 1, 25]
end
check('ohne price gilt der Datenbankpreis (preisart 0)') do
  Interpreter.new.send(:ware_als_xp, { 'item' => item_id }) == [0, item_index, 0, 0]
end
check('unbekannte Ware fällt raus (nil)') do
  Interpreter.new.send(:ware_als_xp, { 'item' => 'gibtsnicht' }).nil?
end
check('XP-Waren zurück in Engine-Form, eigener Preis erhalten') do
  waren = XPDialogBridge.waren_aus_xp([[0, item_index, 1, 25]])
  waren == [{ 'item' => item_id, 'price' => 25 }]
end
check('XP-Waren ohne eigenen Preis: kein price-Schlüssel (DB-Preis)') do
  XPDialogBridge.waren_aus_xp([[0, item_index, 0, 0]]) == [{ 'item' => item_id }]
end

# --- Der Befehl setzt die XP-Flags, das Event wartet -----------------------
Shop.close
NameInput.close
$game_temp.shop_calling = false
$game_temp.name_calling = false
$game_temp.shop_goods = []

inter = Interpreter.new
inter.start([{ 'cmd' => 'shop', 'goods' => [{ 'item' => item_id, 'price' => 25 }] },
             { 'cmd' => 'wait', 'seconds' => 0 }])
inter.update(0.016)
check('Befehl shop setzt shop_calling statt eine Engine-Szene') do
  $game_temp.shop_calling == true && !Shop.active?
end
check('Befehl shop füllt shop_goods im XP-Format') do
  $game_temp.shop_goods == [[0, item_index, 1, 25]]
end
check('Event wartet schon vor dem Szenenwechsel (Ruf-Flag)') do
  XPDialogBridge.shop_wartet?
end

# --- XP::Scene_Map#call_shop wechselt die Szene (echtes XP-Default) --------
karte = XP::Scene_Map.new
karte.call_shop
check('XP Scene_Map#call_shop löscht das Flag und wechselt auf XP::Scene_Shop') do
  $game_temp.shop_calling == false && $scene.is_a?(XP::Scene_Shop)
end
check('XP::Scene_Shop öffnet den Laden mit den Waren des Befehls') do
  XPDialogBridge.laden
  Shop.active? && Shop.waren.first[:id] == item_id && Shop.waren.first[:preis] == 25
end
check('Event wartet weiter, solange der Laden offen ist') { XPDialogBridge.shop_wartet? }
Shop.close
check('nach Shop.close ist das Warten zu Ende') { !XPDialogBridge.shop_wartet? }
check('das Event läuft nach dem Laden weiter (Liste zu Ende)') do
  4.times { inter.update(0.016) }
  !inter.running?
end

check('XP::Scene_Shop geht zurück auf die XP-Karte') do
  $scene = XP::Scene_Shop.new
  XPDialogBridge.laden
  Shop.close
  XPDialogBridge.zurueck_zur_karte
  $scene.is_a?(XP::Scene_Map)
end
check('leere Warenliste: kein Laden, zurück zur Karte (kein Hänger)') do
  $game_temp.shop_goods = []
  Shop.close
  XPDialogBridge.laden
  !Shop.active? && $scene.is_a?(XP::Scene_Map)
end

# --- Namenseingabe --------------------------------------------------------
NameInput.close
$game_temp.name_calling = false
inter_name = Interpreter.new
inter_name.start([{ 'cmd' => 'name_input', 'actor' => held_id, 'max' => 6 },
                  { 'cmd' => 'wait', 'seconds' => 0 }])
inter_name.update(0.016)
check('Befehl name_input setzt die XP-Flags statt eine Engine-Szene') do
  $game_temp.name_calling == true && $game_temp.name_actor_id == held_index &&
    $game_temp.name_max_char == 6 && !NameInput.active?
end
check('Event wartet auf name_calling') { XPDialogBridge.name_wartet? }
XP::Scene_Map.new.call_name
check('XP Scene_Map#call_name löscht das Flag und wechselt auf XP::Scene_Name') do
  $game_temp.name_calling == false && $scene.is_a?(XP::Scene_Name)
end
XPDialogBridge.namenswahl
check('XP::Scene_Name öffnet NameInput für den richtigen Helden') do
  NameInput.active? && NameInput.actor_id.to_s == held_id.to_s
end
NameInput.close
$game_temp.name_calling = false
check('nach dem Schließen ist das Warten zu Ende') { !XPDialogBridge.name_wartet? }
check('unbekannter Held: keine Namenseingabe, zurück zur Karte') do
  $game_temp.name_actor_id = 9999
  XPDialogBridge.namenswahl
  !NameInput.active? && $scene.is_a?(XP::Scene_Map)
end

# --- Fallback ohne XP-Quelle ---------------------------------------------
$game_temp.shop_calling = false
$game_temp.shop_goods = []
Shop.close
XPBoot.instance_variable_set(:@scenes_loaded, false)
check('ohne XP-Szenen ist der XP-Weg aus') { !XPDialogBridge.aktiv? }
inter2 = Interpreter.new
inter2.start([{ 'cmd' => 'shop', 'goods' => [{ 'item' => item_id }] }])
inter2.update(0.016)
check('Fallback: der Befehl öffnet den Engine-Laden direkt') do
  Shop.active? && $game_temp.shop_calling == false
end
Shop.close
XPBoot.instance_variable_set(:@scenes_loaded, true)

# --- Custom-Code: Projekt-Override gewinnt --------------------------------
XP::Scene_Shop.class_eval { def main = :vom_entwickler }
check('Entwickler-Override von Scene_Shop#main gewinnt') do
  XP::Scene_Shop.new.main == :vom_entwickler
end
XPDialogBridge.install!
check('install! ist idempotent (zweiter Aufruf ändert nichts)') do
  XPDialogBridge.install! && XP::Scene_Shop.new.main != :vom_entwickler
end

puts "XP-DIALOG: #{$fail} Fehler"
exit($fail.zero? ? 0 : 1)