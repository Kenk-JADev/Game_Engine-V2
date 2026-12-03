#encoding: utf-8
# ============================================================================
#  xp_defaults_ship.rb - die mitgelieferten Defaults auffrischen.
#
#  UNTERSCHIED zu xp_scripts_import.rb (wichtig):
#    * XPScriptsImport.merge ist für PROJEKTE: es ergänzt nur fehlende Defaults
#      und fasst vorhandene nie an (Custom-Code-Schutz). Ein Entwickler, der ein
#      Default im F11-Editor überschreibt, behält seine Fassung für immer.
#    * XPScriptsShip.merge ist für die MITGELIEFERTEN Daten des Repos
#      (game/data als Vorlage, projekte/dorf als Demo). Wenn sich die
#      kanonischen XP-Defaultscript/ ändern - etwa weil eine Beschriftung
#      lokalisierbar wird - müssen diese beiden Kopien nachziehen, sonst
#      spielt die Vorlage einen veralteten Stand.
#
#  Bewahrt werden auch hier: eigene Projekt-Scripts (alles ausserhalb 000-089)
#  und das projekt-eigene `089 - Main` (der Rune3D-Einstieg mit Fiber).
#
#  Aufruf (schreibt nur mit --write, sonst Trockenlauf):
#     ruby tools/xp_defaults_ship.rb [--write]
#  Als Bibliothek: XPScriptsShip.merge(doc) -> [doc_oder_nil, Meldung]
# ============================================================================

require 'json'
require 'fileutils'

module Rune
  ROOT = File.expand_path('..', __dir__) unless defined?(ROOT)
end
require File.join(Rune::ROOT, 'game', 'engine', 'xp_manifest')
load File.join(Rune::ROOT, 'tools', 'xp_scripts_import.rb')

module XPScriptsShip
  # Ziele im Repo, die die Defaults mitliefern.
  ZIELE = ['game/data/scripts.json', 'projekte/dorf/data/scripts.json'].freeze

  module_function

  # Liefert [neues_dokument, Meldung]; nil = schon auf dem kanonischen Stand.
  def merge(doc)
    liste = doc.is_a?(Array) ? doc : doc['scripts']
    return [nil, 'scripts.json hat keine Scriptliste'] unless liste.is_a?(Array)

    kanonisch = {}
    XPScriptsImport.entries.each { |e| kanonisch[e['xp_default'].to_i] = e }

    projekt = []
    eigener_main = nil
    geaendert = []
    liste.each do |h|
      next unless h.is_a?(Hash)

      nr = XPScriptsImport.default_nummer(h)
      if nr.nil?
        projekt << h
      elsif nr == 89
        # 089 bleibt die Projekt-Fassung (Rune3D-Einstieg läuft als Fiber).
        eigener_main = h
      else
        soll = kanonisch[nr]
        next if soll.nil?

        geaendert << nr if h['code'] != soll['code']
      end
    end
    fehlend = kanonisch.keys.reject { |nr| nr == 89 || liste.any? { |h| h.is_a?(Hash) && XPScriptsImport.default_nummer(h) == nr } }
    return [nil, 'mitgelieferte Defaults sind auf dem kanonischen Stand'] if geaendert.empty? && fehlend.empty?

    defaults = (0..88).filter_map { |nr| kanonisch[nr] }
    main = eigener_main || kanonisch[89]
    neu = defaults + projekt + [main]
    out = doc.is_a?(Array) ? neu : doc.merge('scripts' => neu)
    meldung = "#{geaendert.size} Defaults aufgefrischt, #{fehlend.size} ergänzt " \
              "(#{projekt.size} Projekt-Scripts und eigenes Main bewahrt)"
    [out, meldung]
  end

  def run(write: false)
    meldungen = []
    ZIELE.each do |rel|
      pfad = File.join(Rune::ROOT, rel)
      unless File.exist?(pfad)
        meldungen << "#{rel}: fehlt"
        next
      end
      doc = JSON.parse(File.read(pfad, encoding: 'UTF-8'))
      neu, meldung = merge(doc)
      meldungen << "#{rel}: #{meldung}"
      next if neu.nil? || !write

      FileUtils.cp(pfad, "#{pfad}.bak")
      File.write(pfad, JSON.pretty_generate(neu) + "\n", encoding: 'UTF-8')
    end
    meldungen
  end
end

if $PROGRAM_NAME == __FILE__
  puts XPScriptsShip.run(write: ARGV.include?('--write'))
end
