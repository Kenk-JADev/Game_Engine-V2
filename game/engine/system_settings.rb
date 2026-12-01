#encoding: utf-8
# ============================================================================
#  system_settings.rb - das F9-Register "System" als Spieleinstellung (B5).
#
#  Ein einziger Datensatz in database.json["system"]. F9 pflegt sechs Felder:
#    party       Startparty (Helden-IDs)     -> Party.setup
#    title_bgm   Titelmusik                  -> Scene_Title
#    battle_bgm  Kampfmusik                  -> Battle.musik_start
#    gameover_me Game-Over-Klang             -> Scene_Gameover
#    cursor_se   Cursor-Klang                -> Scene_Selectable#klick
#    cancel_se   Abbruch-Klang               -> Scene_Selectable#ablehnen
#
#  Feldvertrag: F9 schreibt einen nackten Namen, XP-Daten schreiben einen
#  AudioFile-Hash {name:, volume:, pitch:}. Beides gilt; ein leerer Name heißt
#  "nicht gepflegt" und lässt das bisherige Verhalten unverändert.
#
#  Die Startparty nennt F9 beim Namen, XP als 1-basierte Nummer - beides wird
#  auf die Helden der Datenbank abgebildet. Eine leere Liste bedeutet weiter
#  "alle Helden" (XP Game_Party#setup_members).
#
#  Kopflos testbar: ruby -I game/engine tools/system_settings_test.rb
# ============================================================================

module SystemSettings
  # XP-Lautstärken: Musik 100 %, Klänge 80 %.
  STANDARD_LAUT = { 'title_bgm' => 100, 'battle_bgm' => 100, 'gameover_me' => 100,
                    'cursor_se' => 80, 'cancel_se' => 80 }.freeze

  module_function

  def abschnitt(db = nil)
    quelle = db
    if quelle.nil?
      return {} unless defined?(::Database) && ::Database.respond_to?(:database)

      quelle = ::Database.database
    end
    return {} unless quelle.is_a?(Hash)

    wert = quelle['system']
    wert.is_a?(Hash) ? wert : {}
  end

  # [Name, Lautstärke 0..100, Pitch 50..150] oder nil (nicht gepflegt).
  def audio(wert, standard_laut = 100)
    if wert.is_a?(Hash)
      name = wert['name'].to_s.strip
      return nil if name.empty?

      laut = wert['volume'].nil? ? standard_laut : wert['volume'].to_f
      pitch = wert['pitch'].nil? ? 100 : wert['pitch'].to_f
    else
      name = wert.to_s.strip
      return nil if name.empty?

      laut = standard_laut.to_f
      pitch = 100.0
    end
    [name, laut.clamp(0.0, 100.0), pitch.clamp(50.0, 150.0).round]
  end

  def eintrag(feld, db = nil)
    audio(abschnitt(db)[feld.to_s], STANDARD_LAUT.fetch(feld.to_s, 100))
  end

  # Klang für Rune::Sound (Lautstärke 0..1 statt 0..100).
  def klang(feld, db = nil)
    wert = eintrag(feld, db)
    return nil unless wert

    [wert[0], wert[1] / 100.0]
  end

  # Musik starten. Ohne Audio-Schicht bleibt die prozedurale Klangschleife;
  # ohne beides passiert nichts (kopflose Tests).
  def bgm(feld, db = nil)
    wert = eintrag(feld, db)
    return false unless wert

    name, laut, pitch = wert
    if defined?(Audio) && Audio.respond_to?(:bgm_play)
      Audio.bgm_play(name, laut, pitch)
    elsif defined?(Rune::Sound) && Rune::Sound.respond_to?(:loop)
      Rune::Sound.loop(name, laut / 100.0)
    else
      return false
    end
    Rune::Log.info("System: #{feld} = #{name}") if defined?(Rune::Log)
    true
  end

  # Einmaliger Klang (ME) - verstummt die Musik wie in XP.
  def me(feld, db = nil)
    wert = eintrag(feld, db)
    return false unless wert

    name, laut, pitch = wert
    if defined?(Audio) && Audio.respond_to?(:me_play)
      Audio.me_play(name, laut, pitch)
    elsif defined?(Rune::Sound) && Rune::Sound.respond_to?(:play)
      Rune::Sound.play(name, laut / 100.0)
    else
      return false
    end
    Rune::Log.info("System: #{feld} = #{name}") if defined?(Rune::Log)
    true
  end

  # Startparty als Helden-IDs in der gepflegten Reihenfolge. Leer = alle.
  def startparty(db)
    return [] unless db.is_a?(Hash)

    sys = db['system'].is_a?(Hash) ? db['system'] : {}
    helden = db['actors'].is_a?(Array) ? db['actors'].select { |a| a.is_a?(Hash) } : []
    return [] if helden.empty?

    liste = sys['party']
    liste = sys['party_members'] unless liste.is_a?(Array) && !liste.empty?
    return [] unless liste.is_a?(Array)

    liste.filter_map do |eintrag|
      key = eintrag.to_s.strip
      next nil if key.empty?

      treffer = helden.find do |a|
        a['id'].to_s.casecmp?(key) || a['name'].to_s.casecmp?(key)
      end
      next treffer['id'].to_s if treffer

      nr = key.to_i
      next helden[nr - 1]['id'].to_s if /\A\d+\z/.match?(key) && nr >= 1 && nr <= helden.size

      nil
    end.uniq
  end
end
