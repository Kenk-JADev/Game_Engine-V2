#encoding: utf-8
# ============================================================================
#  Kopfloser Test für ROADMAP A8 / Schritt B-5: Backend-Klassifikation der
#  Engine-Module (Zielarchitektur A0) und Entfernung toter Doppellogik.
#
#     ruby -I game/engine tools/backend_test.rb
#  Exit-Code 0 = alles grün.
# ============================================================================

ROOT = File.expand_path('..', __dir__)
$LOAD_PATH.unshift(File.join(ROOT, 'game', 'engine'))
require 'backend'

$fail = 0
def check(name)
  ok = yield
  puts(ok ? "  ok   #{name}" : "  FAIL #{name}")
  $fail += 1 unless ok
rescue StandardError => e
  puts "  FAIL #{name} (#{e.class}: #{e.message})"
  $fail += 1
end

# --- Klassifikation vollständig und konsistent -----------------------------
engine_dateien = Dir[File.join(ROOT, 'game', 'engine', '*.rb')]
                   .map { |p| File.basename(p, '.rb') }
klassifizierbar = engine_dateien - Backend::AUSGENOMMEN

check('alle Engine-Module klassifiziert') do
  (klassifizierbar - Backend::ROLLEN.keys).empty?
end
check('keine Karteileiche in ROLLEN (Datei fehlt)') do
  (Backend::ROLLEN.keys - engine_dateien).empty?
end
check('nur gültige Rollen') do
  Backend::ROLLEN.values.all? { |r| %i[backend uebergang].include?(r) }
end
check('Ausgenommene sind nicht klassifiziert') do
  (Backend::AUSGENOMMEN & Backend::ROLLEN.keys).empty?
end

# --- Tote Doppellogik entfernt (B-5) ---------------------------------------
check('launcher.rb entfernt (toter Code, ersetzt durch Scene_Title)') do
  !File.exist?(File.join(ROOT, 'game', 'engine', 'launcher.rb'))
end
check('launcher nicht in ROLLEN') { !Backend::ROLLEN.key?('launcher') }
check('boot.rb requiret launcher nicht') do
  !File.read(File.join(ROOT, 'game', 'engine', 'boot.rb'), encoding: 'utf-8')
       .match?(/^\s*require\s+'launcher'/)
end

# --- Backend-Module sind gebootet ------------------------------------------
boot = File.read(File.join(ROOT, 'game', 'engine', 'boot.rb'), encoding: 'utf-8')
requires = boot.scan(/^\s*require\s+'([^']+)'/).flatten
check('alle Backend-Module in boot.rb requiret') do
  (Backend.backend_modules - requires).empty?
end
check('backend.rb selbst in boot.rb requiret') { requires.include?('backend') }

# --- API -------------------------------------------------------------------
check('Backend.role(:graphics) = :backend') { Backend.role('graphics') == :backend }
check('Backend.backend?(graphics)') { Backend.backend?('graphics') }
check('Backend.uebergang?(interpreter)') { Backend.uebergang?('interpreter') }
check('Backend.role(unbekannt) = nil') { Backend.role('gibtsnicht').nil? }
check('interpreter als Übergangsgerüst markiert') { Backend.uebergang?('interpreter') }
check('scene_title als Übergangsgerüst markiert') { Backend.uebergang?('scene_title') }
check('rgss als Backend markiert') { Backend.backend?('rgss') }
check('party als Backend markiert (XP Game_Party delegiert)') { Backend.backend?('party') }
check('backend_modules sortiert + eindeutig') do
  Backend.backend_modules == Backend.backend_modules.sort.uniq
end
check('bericht nennt beide Gruppen') do
  Backend.bericht.include?('Backend') && Backend.bericht.include?('Übergangsgerüst')
end

# --- Kernzuordnung (Architektur A0) ----------------------------------------
check('RGSS-Primitive sind Backend') do
  %w[graphics rgss rgss_data rgss_font rpg].all? { |m| Backend.backend?(m) }
end
check('XP-Loader/Brücken sind Backend') do
  %w[xp_boot xp_interpreter xp_command_bridge xp_scenes].all? { |m| Backend.backend?(m) }
end
check('Spiellogik-Szenen sind Übergangsgerüst') do
  %w[scene_title scene_map scene_file scene_gameover].all? { |m| Backend.uebergang?(m) }
end
check('Befehlsausführung ist Übergangsgerüst') do
  %w[interpreter event_runtime].all? { |m| Backend.uebergang?(m) }
end

puts
puts Backend.bericht
if $fail.zero?
  puts "BACKEND-TEST OK (#{$fail} Fehler)"
  exit 0
else
  puts "BACKEND-TEST FEHLGESCHLAGEN (#{$fail} Fehler)"
  exit 1
end