#encoding: utf-8
# ============================================================================
#  Issues — das Laufzeit-Backlog des SPIELS (Etappe 18h).
#
#  Fehler, die das Spiel beim Interpretieren/Laden erkennt (unbekannte
#  Kommandos, fehlende Scripts/Items, unbekannte Wetter-Typen, defekte
#  Projekt-Texturen), landen hier statt nur im Log. Der aktuelle Stand wird
#  nach jeder Meldung nach log/issues.json geschrieben — die Datei ist damit
#  immer der aktuelle Fehlerzustand der laufenden Session.
#
#  Aufrufe:
#    Issues.report('Interpreter', "unbekanntes Kommando 'quatsch'")
#    Issues.report('Party', "unbekanntes Item 'xyz'", severity: 'error')
#    Issues.clear!          # bei Game.setup (F5 startet die Sammlung neu)
#    Issues.count / Issues.all / Issues.dump!
# ============================================================================

module Issues
  PATH = File.join('log', 'issues.json')

  module_function

  def clear!
    @list = []
    File.delete(PATH) if File.exist?(PATH)
    nil
  end

  def all
    @list ||= []
  end

  def count
    all.size
  end

  # Eine Meldung aufnehmen: landet im Log UND im Backlog (issues.json).
  # B8: optional `location` (Hash mit map/event/path/object/command) verortet
  # die Meldung, damit die F10-Problemliste zum Auslöser springen kann. Ohne
  # location bleibt das Format unverändert (alte Aufrufer unaffected).
  def report(area, msg, severity: 'warn', location: nil)
    entry = {
      'area'     => area.to_s,
      'severity' => severity == 'error' ? 'error' : 'warn',
      'message'  => msg.to_s,
      'time'     => Time.now.strftime('%Y-%m-%d %H:%M:%S')
    }
    ort = ort_normalisieren(location)
    entry['location'] = ort unless ort.empty?
    all << entry
    line = "[Backlog] #{entry['area']}: #{entry['message']}"
    severity == 'error' ? Rune::Log.error(line) : Rune::Log.warn(line)
    dump!
    entry
  end

  # B8: Severity-/Bereichs-Filter für die Live-Problemliste. severity nil =
  # alle, sonst 'error'/'warn'; area nil = alle, sonst Teilstring (ohne Case).
  def filter(severity: nil, area: nil)
    all.select do |e|
      (severity.nil? || e['severity'] == severity.to_s) &&
        (area.nil? || e['area'].to_s.downcase.include?(area.to_s.downcase))
    end
  end

  # B8: Zähler für die Kopfzeile der Problemliste (Fehler/Warnungen/gesamt).
  def counts
    fehler = all.count { |e| e['severity'] == 'error' }
    { 'error' => fehler, 'warn' => all.size - fehler, 'total' => all.size }
  end

  # Nur die bekannten Ort-Schlüssel übernehmen, alles zu String machen.
  def ort_normalisieren(location)
    return {} unless location.is_a?(Hash)

    %w[map event path object command].each_with_object({}) do |schluessel, ort|
      wert = location[schluessel] || location[schluessel.to_sym]
      ort[schluessel] = wert.to_s unless wert.nil? || wert.to_s.empty?
    end
  end

  # Backlog nach log/issues.json schreiben (Verzeichnis notfalls anlegen).
  def dump!
    Dir.mkdir('log') unless Dir.exist?('log')
    File.write(PATH, JSON.pretty_generate('issues' => all))
    PATH
  rescue StandardError => e
    Rune::Log.warn("Issues: Konnte #{PATH} nicht schreiben: #{e.message}")
    nil
  end
end
