#encoding: utf-8
# ============================================================================
#  Projekte: jedes Spiel ist ein eigener Ordner unter projekte/<name>/ mit
#  einem data/-Verzeichnis (system.json + maps/*.json) - wie beim RPG Maker.
#
#  Ohne Adminrechte und ohne Engine testbar: ruby -I game/engine tools/project_test.rb
# ============================================================================

require 'fileutils'
require 'json'

module Project
  BASE = File.join(Rune::ROOT, 'projekte')

  module_function

  # Alle Projektnamen (Ordner mit data/system.json), sortiert.
  def list
    return [] unless Dir.exist?(BASE)
    Dir.children(BASE)
       .select { |d| File.exist?(File.join(BASE, d, 'data', 'system.json')) }
       .sort
  end

  def path(name) = File.join(BASE, name)
  def data_path(name) = File.join(path(name), 'data')

  def valid?(name) = list.include?(name)

  # Bevorzugtes Projekt für den internen Start (AB, ohne Launcher):
  # zuletzt gespielt (last_played aus system.json), sonst das erste
  # alphabetisch. nil, wenn kein Projekt existiert.
  def preferred
    names = list
    return nil if names.empty?

    best = nil
    best_last = ''
    names.each do |n|
      last = read_system(n)['last_played'].to_s
      next if last.empty? || last <= best_last

      best = n
      best_last = last
    end
    best || names.first
  end

  def read_system(name)
    p = File.join(data_path(name), 'system.json')
    return {} unless File.exist?(p)
    JSON.parse(File.read(p, encoding: 'UTF-8'))
  rescue StandardError
    {}
  end

  # Anzeigename des Projekts (aus system.json, sonst Ordnername).
  def title(name)
    read_system(name)['name'] || name
  end

  # Kurzinfo für den Titelbildschirm: Titel, Kartenanzahl, Spielstände,
  # zuletzt gespielt.
  def info(name)
    maps = begin
      Dir.children(File.join(data_path(name), 'maps')).count { |f| f =~ /\.json$/i }
    rescue StandardError
      0
    end
    saves = (1..3).count { |s| File.exist?(File.join(saves_dir(name), "slot#{s}.json")) }
    { 'title' => read_system(name)['name'] || name,
      'maps'  => maps,
      'saves' => saves,
      'last'  => read_system(name)['last_played'] }
  end

  # Beim Parsen doppelte Felder nicht still zusammenfallen lassen. Die
  # Startposition und unbekannte Projektdaten gehören dem Benutzer.
  class UniqueSystemObject < Hash
    def []=(key, value)
      raise JSON::ParserError, "doppeltes Feld #{key.inspect}" if key?(key)

      super
    end
  end

  # "Zuletzt gespielt" beim Start vermerken. Lesen und Parsen passieren unter
  # einem exklusiven flock (mehrere Spiele koordinieren sich darüber); der
  # Schreibvorgang selbst ist seit A9 atomar wie write_json (Z8): erst eine
  # vollständige Temp-Datei, dann Austausch. Ein Abbruch zwischen Schreiben
  # und Austausch hinterlässt damit keine verkürzte system.json mehr.
  # Das flock wird vor dem Austausch losgelassen (der eigene Handle hätte
  # unter Windows kein Delete-Sharing); das Zeitfenster ist winzig und der
  # Zeitstempel optional. Bei Konflikt/ungültigem JSON wird NICHTS geschrieben
  # - insbesondere niemals eine leere Ersatzdatei.
  def touch(name)
    path = File.join(data_path(name), 'system.json')
    sys = nil
    File.open(path, 'r+b') do |file|
      unless file.flock(File::LOCK_EX | File::LOCK_NB)
        Rune::Log.warn('Projekt: Zeitstempel übersprungen, system.json wird verwendet')
        return false
      end
      source = file.read.force_encoding(Encoding::UTF_8)
      sys = JSON.parse(source, object_class: UniqueSystemObject)
      raise JSON::ParserError, 'system.json ist kein Objekt' unless sys.is_a?(Hash)

      sys.store('last_played', Time.now.strftime('%Y-%m-%d %H:%M'))
    end
    # Atomarer Austausch über dieselbe Z8-Routine wie Karten/Spielstände.
    write_json(path, sys)
  rescue JSON::JSONError, EncodingError, SystemCallError, IOError => e
    Rune::Log.warn("Projekt: Zeitstempel nicht gespeichert: #{e.message}")
    false
  end

  # Projektordner komplett entfernen.
  def delete(name)
    FileUtils.rm_rf(path(name))
  end

  # ------------------------------------------------- Schreiben (atomar, Z8)

  # JSON erst vollständig NEBEN dem Ziel schreiben, dann austauschen - dieselbe
  # Regel wie beim Editor (document_store_win.h) und den Karten. Bricht ein
  # Schreibvorgang ab (Platte voll, Absturz, Stromausfall), bleibt die alte
  # Datei unverkürzt stehen; Leser sehen entweder den alten oder den neuen
  # Stand, nie eine halbe Datei. Ruby File.rename ersetzt unter Windows ein
  # vorhandenes Ziel (MoveFileEx mit MOVEFILE_REPLACE_EXISTING).
  def write_json(path, data)
    tmp = "#{path}.rune-#{Process.pid}-#{rand(1_000_000)}.tmp"
    File.open(tmp, 'wb') do |file|
      file.write(JSON.pretty_generate(data) + "\n")
      file.flush
      file.fsync
    end
    File.rename(tmp, path)
    true
  rescue SystemCallError, IOError, JSON::JSONError => e
    Rune::Log.warn("Projekt: #{File.basename(path)} nicht geschrieben: #{e.message}")
    begin
      File.delete(tmp) if tmp && File.exist?(tmp)
    rescue SystemCallError
      nil
    end
    false
  end

  # ---------------------------------------------------- Spielstände (Etappe 10)

  def saves_dir(name) = File.join(path(name), 'saves')

  # Spielstand ablegen: JSON unter projekte/<name>/saves/slot<N>.json.
  # Atomar (write_json): ein abgebrochener Speichervorgang darf den alten
  # Spielstand nicht zerstören. false, wenn nicht geschrieben werden konnte.
  def save(name, slot, data)
    FileUtils.mkdir_p(saves_dir(name))
    write_json(File.join(saves_dir(name), "slot#{slot}.json"), data)
  end

  # Spielstand lesen; nil, wenn der Slot leer/kaputt ist.
  def load_save(name, slot)
    p = File.join(saves_dir(name), "slot#{slot}.json")
    return nil unless File.exist?(p)
    JSON.parse(File.read(p, encoding: 'UTF-8'))
  rescue StandardError
    nil
  end

  # Kurzinfo eines Slots (für Menü/Titelbildschirm): nil oder Zeit+Karte.
  # A9: dazu die Gesichter der ersten vier Helden für die Slot-Vorschau
  # (XP Scene_File zeichnet face_name); alte Spielstände ohne 'party'
  # liefern eine leere Liste, keine nil.
  def save_info(name, slot)
    d = load_save(name, slot)
    return nil unless d.is_a?(Hash)

    faces = Array(d.dig('party', 'actors')).filter_map do |a|
      next unless a.is_a?(Hash)

      { 'name' => a['name'].to_s, 'face_key' => a['face_key'].to_s }
    end.first(4)
    { 'saved' => d['saved'], 'map' => d['map'], 'time' => d['time'], 'faces' => faces }
  end

  # Höchster belegter Slot (3..1), nil wenn keine Spielstände existieren.
  def latest_save(name)
    3.downto(1) do |s|
      return s if File.exist?(File.join(saves_dir(name), "slot#{s}.json"))
    end
    nil
  end

  def has_saves?(name) = !latest_save(name).nil?

  # Aus einem Anzeigennamen einen Ordnernamen machen: "Meine Welt 2" -> meine_welt_2
  def slug(name)
    s = name.to_s.downcase
    s = s.tr('äöüß', 'aous')
    s = s.gsub(/[^a-z0-9]+/, '_').gsub(/_+/, '_').gsub(/^_|_$/, '')
    s.empty? ? 'projekt' : s[0, 32]
  end

  # Slug, der noch nicht existiert (notfalls mit _2, _3 ...).
  def unique_slug(name)
    base = slug(name)
    return base unless valid?(base)
    n = 2
    n += 1 while valid?("#{base}_#{n}")
    "#{base}_#{n}"
  end

  # Mini-Datenbank für neue Projekte (Y3/XP): ein Start-Held und ein
  # Start-Item. Leere Arrays würden die Party leer lassen und jeden Kampf
  # mit "keine Helden" abbrechen; XP kopiert die Default-Akteure ($data_actors).
  # Der Editor (create_project) spiegelt denselben Inhalt.
  def starter_database
    { 'gold' => 0,
      'actors' => [{ 'id' => 'held', 'name' => 'Held', 'class' => 'Abenteurer',
                     'level' => 1, 'hp' => 100, 'mp' => 20, 'atk' => 10,
                     'def' => 8, 'spi' => 8, 'agi' => 8, 'exp' => 0 }],
      'items' => [{ 'id' => 'heiltrank', 'name' => 'Heiltrank', 'kind' => 'heal',
                    'power' => 40, 'price' => 25, 'start' => 1,
                    'desc' => 'Heilt 40 HP eines Helden.' }],
      'enemies' => [],
      'troops' => [],
      # 20a: Bereiche vorhanden, aber leer - der Editor-Reiter fehlt noch.
      'skills' => [],
      'states' => [] }
  end

  # Neues Projekt anlegen: leere Welt (nur Gras), Startpunkt in der Mitte,
  # Mini-Datenbank mit Start-Held (Y3). Rückgabe: der Projektordnername,
  # "" wenn eine Datei nicht geschrieben werden konnte (der angelegte Ordner
  # bleibt dann als Hinweis stehen - wie create_project im Editor).
  def create(title)
    name = unique_slug(title)
    Dir.mkdir(BASE) unless Dir.exist?(BASE)
    Dir.mkdir(path(name))
    Dir.mkdir(data_path(name))
    Dir.mkdir(File.join(data_path(name), 'maps'))

    system = {
      'name'      => title.to_s,
      'start'     => { 'map' => 'welt01', 'x' => 0.0, 'z' => 0.0, 'yaw' => Math::PI },
      'switches'  => {},
      'variables' => {},
    }
    # Y3: Start-Held + Start-Item wie im Editor-Pfad (nie leere Arrays).
    angelegt = write_json(File.join(data_path(name), 'system.json'), system) &&
               write_json(File.join(data_path(name), 'database.json'), starter_database)
    return '' unless angelegt

    map = {
      'name'     => 'Neue Welt',
      # Neue Karten sind flach (Etappe 17b): Berge pro Karte zuschaltbar.
      'terrain'  => { 'width' => 240, 'height' => 240, 'resolution' => 192,
                      'seed' => rand(1..9999), 'amplitude' => 0.0 },
      'objects'  => [],
      'events'   => [],
      'start'    => { 'x' => 0.0, 'z' => 0.0 },
      'fog'      => { 'on' => false, 'far' => 180.0, 'color' => 0xBFD8EC },
      'panorama' => { 'color' => 0x3D6FB5 },
      'note'     => '',
    }
    return '' unless write_json(File.join(data_path(name), 'maps', 'welt01.json'), map)
    name
  end

  # Beim allerersten Start: das Demo-Projekt "dorf" aus game/data erzeugen,
  # damit der Titelbildschirm nicht leer ist.
  def ensure_demo
    return if list.any?
    Dir.mkdir(BASE) unless Dir.exist?(BASE)
    Dir.mkdir(path('dorf'))
    FileUtils.cp_r(File.join(Database::DEFAULT_ROOT), data_path('dorf'))
    'dorf'
  end

  # Nächste freie Karten-ID: welt01, welt02, ...
  def next_map_id
    ids = Database.map_ids
    n = 1
    n += 1 while ids.include?(format('welt%02d', n))
    format('welt%02d', n)
  end

  # Neue leere Karte im aktiven Projekt anlegen (flach, Etappe 17b) und als
  # JSON ablegen. Rückgabe: die Karten-ID.
  def create_map(name = 'Neue Welt')
    id = next_map_id
    dir = File.join(Database.root, 'maps')
    FileUtils.mkdir_p(dir)
    map = {
      'name'     => name,
      'terrain'  => { 'width' => 240, 'height' => 240, 'resolution' => 192,
                      'seed' => rand(1..9999), 'amplitude' => 0.0 },
      'objects'  => [],
      'events'   => [],
      'start'    => { 'x' => 0.0, 'z' => 0.0 },
      'fog'      => { 'on' => false, 'far' => 180.0, 'color' => 0xBFD8EC },
      'panorama' => { 'color' => 0x3D6FB5 },
      'note'     => '',
    }
    # Atomar wie alle Projektdateien: eine halb geschriebene Karte würde beim
    # nächsten Öffnen als kaputtes JSON liegen bleiben.
    return nil unless write_json(File.join(dir, "#{id}.json"), map)
    id
  end
end
