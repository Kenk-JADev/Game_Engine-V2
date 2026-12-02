#encoding: utf-8
# ============================================================================
#  XP-Defaultscripts in die scripts.json eines bestehenden Projekts eintragen
#  (Etappe 28). Neue Projekte bekommen sie bereits vom Editor.
#
#    ruby tools/xp_scripts_import.rb projekte/dorf          # Vorschau
#    ruby tools/xp_scripts_import.rb projekte/dorf --write  # schreiben
#
#  - Reihenfolge wie RPG Maker XP: 000-088 oben, Projekt-Scripts darunter
#    ("über Main"), 089 Main als letzter Eintrag.
#  - Vorhandene Einträge bleiben unverändert und in ihrer Reihenfolge.
#  - Ist schon ein xp_default-Eintrag vorhanden, ändert das Werkzeug nichts.
#  - Vor dem Schreiben wird scripts.json.bak angelegt.
#  - autoload folgt game/engine/xp_manifest.rb: nur :definition-Dateien aktiv.
# ============================================================================
require 'json'
require 'fileutils'

module Rune
  ROOT = File.expand_path('..', __dir__) unless defined?(ROOT)
end
$LOAD_PATH.unshift(File.join(Rune::ROOT, 'game', 'engine'))
require 'xp_manifest'

module XPScriptsImport
  module_function

  def entries
    Rune::XPManifest.entries.map do |e|
      code = File.read(e.file, encoding: 'UTF-8').delete_prefix("\uFEFF")
      { 'name' => format('%03d - %s', e.number, e.name), 'xp_default' => format('%03d', e.number),
        'autoload' => e.stage == :definition, 'code' => code }
    end
  end

  # Liefert [neues_dokument, Meldung]; neues_dokument nil = nichts zu tun.
  #
  # Ergänzt NUR fehlende Defaults. Ein vorhandener Eintrag wird nie angefasst -
  # weder Code noch Name, autoload oder Reihenfolge. Das ist der Custom-Code-
  # Schutz: hat ein Entwickler ein Defaultscript im F11-Editor überschrieben,
  # bleibt seine Fassung stehen. Auch ein Projekt mit nur "089 - Main" bekommt
  # so die übrigen 89 (früher brach der Import ab, sobald EIN Default da war).
  def merge(doc)
    list = doc.is_a?(Array) ? doc : doc['scripts']
    return [nil, 'scripts.json hat keine Scriptliste'] unless list.is_a?(Array)

    vorhanden = {}
    liste = list.select { |h| h.is_a?(Hash) }
    liste.each do |h|
      nr = default_nummer(h)
      vorhanden[nr] = h if nr
    end
    fehlend = entries.reject { |e| vorhanden.key?(e['xp_default'].to_i) }
    return [nil, 'XP-Defaultscripts sind vollständig eingetragen'] if fehlend.empty?

    # XP-Konvention: Defaults in Nummernreihenfolge oben, eigene Scripts
    # darunter, 089 Main ganz unten. Vorhandene Defaults behalten ihren Platz
    # in der Liste der Defaults (nach Nummer), nicht ihre alte Listenposition -
    # die Reihenfolge der Defaults ist in XP die Nummernreihenfolge.
    projekt = liste.reject { |h| default_nummer(h) }
    defaults = entries.map { |e| vorhanden[e['xp_default'].to_i] || e }
    main = defaults.pop
    neu = defaults + projekt + [main]
    out = doc.is_a?(Array) ? neu : doc.merge('scripts' => neu)
    [out, "#{fehlend.size} fehlende XP-Defaultscripts ergänzt " \
          "(#{vorhanden.size} vorhandene unverändert, #{projekt.size} Projekt-Scripts)"]
  end

  # Nummer eines Default-Eintrags, sonst nil. XP-Schlüssel hat Vorrang vor dem
  # Namen - ein umbenanntes Default bleibt damit dasselbe Default. Nur 000-089
  # sind Defaults: ein Projekt-Script "100 - Mein Zeug" bleibt ein Projekt-
  # Script und behält seinen Platz.
  def default_nummer(eintrag)
    return nil unless eintrag.is_a?(Hash)

    nr = if eintrag.key?('xp_default')
           eintrag['xp_default'].to_s.to_i
         else
           treffer = eintrag['name'].to_s.match(/\A(\d{3})\s*-/)
           treffer && treffer[1].to_i
         end
    nr.is_a?(Integer) && nr.between?(0, 89) ? nr : nil
  end
end

if $PROGRAM_NAME == __FILE__
  projekt = ARGV.find { |a| !a.start_with?('--') }
  abort 'Aufruf: ruby tools/xp_scripts_import.rb <projektordner> [--write]' unless projekt
  path = File.join(projekt, 'data', 'scripts.json')
  doc = File.exist?(path) ? JSON.parse(File.read(path, encoding: 'UTF-8')) : { 'scripts' => [] }
  neu, meldung = XPScriptsImport.merge(doc)
  puts meldung
  exit 0 unless neu
  if ARGV.include?('--write')
    FileUtils.cp(path, "#{path}.bak") if File.exist?(path)
    File.write(path, JSON.pretty_generate(neu) + "\n", encoding: 'UTF-8')
    puts "geschrieben: #{path}"
  else
    puts 'Vorschau - mit --write schreiben.'
  end
end
