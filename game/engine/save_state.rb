#encoding: utf-8
# ============================================================================
#  SaveState (A9) — der RGSS-Anteil im Spielstand.
#
#  XP sichert seine $game_*-Objekte per Marshal. Rune3D hält die Wahrheit in
#  den Backend-Modulen (Party, GameState, ScreenFx, Pictures, Weather, Audio);
#  was davon NICHT schon über GameState/Party/system_snapshot im Spielstand
#  steckt, sammelt dieses Modul als JSON-fähigen Hash unter dem Schlüssel
#  'rgss' und stellt es beim Laden wieder her:
#
#    * $game_system: Nachrichten-Position/-Rahmen, Windowskin, Kampf-/Menü-
#      Musik und die gerade laufende BGM/BGS (XP: @playing_bgm/@playing_bgs).
#    * Bildschirm: Farbton (ScreenFx) und Wetter (Weather). Blitz/Wackeln
#      sind flüchtig wie in XP und werden bewusst NICHT gespeichert.
#    * Bilder (Pictures 231-235): Datei, Lage, Zoom, Deckkraft, Blend,
#      Ursprung, Drehung/Winkel und Tönung.
#
#  Alles ist defensiv: fehlt ein Backend (kopflose Tests, abgespeckter Boot),
#  wird der Abschnitt übersprungen statt zu crashen. Alte Spielstände ohne
#  'rgss' laden unverändert weiter.
# ============================================================================

module SaveState
  module_function

  # Vollständiger RGSS-Snapshot als JSON-fähiger Hash (String-Schlüssel).
  def snapshot
    snap = {}
    sys = game_system_snapshot
    snap['game_system'] = sys if sys && !sys.empty?
    scr = screen_snapshot
    snap['screen'] = scr unless scr.empty?
    pics = pictures_snapshot
    snap['pictures'] = pics unless pics.empty?
    snap
  end

  # Gegenstück zu snapshot; nil/kein Hash (alter Spielstand) ist ein Noop.
  def restore!(snap)
    return false unless snap.is_a?(Hash)

    restore_game_system!(snap['game_system'])
    restore_screen!(snap['screen'])
    restore_pictures!(snap['pictures'])
    true
  end

  # ------------------------------------------------------------- $game_system

  def game_system_snapshot
    return nil unless defined?($game_system) && $game_system

    gs = $game_system
    out = {}
    out['message_position'] = gs.message_position.to_i if gs.respond_to?(:message_position)
    out['message_frame']    = gs.message_frame.to_i    if gs.respond_to?(:message_frame)
    out['windowskin_name']  = gs.windowskin_name.to_s  if gs.respond_to?(:windowskin_name)
    %w[battle_bgm battle_end_me menu_bgm].each do |feld|
      out[feld] = audio_hash(gs.public_send(feld)) if gs.respond_to?(feld)
    end
    out['bgm'] = audio_hash(gs.playing_bgm) if gs.respond_to?(:playing_bgm)
    out['bgs'] = audio_hash(gs.playing_bgs) if gs.respond_to?(:playing_bgs)
    out.compact
  end

  def restore_game_system!(hash)
    return unless defined?($game_system) && $game_system && hash.is_a?(Hash)

    gs = $game_system
    if hash.key?('message_position') && gs.respond_to?(:message_position=)
      gs.message_position = hash['message_position'].to_i
    end
    if hash.key?('message_frame') && gs.respond_to?(:message_frame=)
      gs.message_frame = hash['message_frame'].to_i
    end
    if hash.key?('windowskin_name') && gs.respond_to?(:windowskin_name=)
      gs.windowskin_name = hash['windowskin_name'].to_s
    end
    %w[battle_bgm battle_end_me menu_bgm].each do |feld|
      next unless hash[feld].is_a?(Hash) && gs.respond_to?("#{feld}=")

      gs.public_send("#{feld}=", hash[feld])
    end
    # Laufende Musik erst NACH dem Kartenwechsel wieder anwerfen (main ruft
    # restore! nach enter_map auf), sonst überschreibt die Karten-BGM sie.
    gs.bgm_play(hash['bgm']) if hash['bgm'].is_a?(Hash) && gs.respond_to?(:bgm_play)
    gs.bgs_play(hash['bgs']) if hash['bgs'].is_a?(Hash) && gs.respond_to?(:bgs_play)
  end

  # AudioFile (RPG::AudioFile), Hash oder nackter Name -> String-Hash.
  def audio_hash(audio)
    return nil if audio.nil?

    if audio.respond_to?(:name)
      { 'name'   => audio.name.to_s,
        'volume' => (audio.respond_to?(:volume) ? audio.volume : 100).to_i,
        'pitch'  => (audio.respond_to?(:pitch) ? audio.pitch : 100).to_i }
    elsif audio.is_a?(Hash)
      { 'name'   => (audio['name'] || audio[:name]).to_s,
        'volume' => (audio['volume'] || audio[:volume] || 100).to_i,
        'pitch'  => (audio['pitch'] || audio[:pitch] || 100).to_i }
    else
      { 'name' => audio.to_s, 'volume' => 100, 'pitch' => 100 }
    end
  end

  # --------------------------------------------------------------- Bildschirm

  def screen_snapshot
    out = {}
    if defined?(ScreenFx) && ScreenFx.respond_to?(:tone_aktuell)
      t = ScreenFx.tone_aktuell
      out['tone'] = tone_hash(t) if t.is_a?(Hash)
    end
    if defined?(Weather) && Weather.respond_to?(:type) && Weather.type.to_s != 'kein'
      out['weather'] = { 'type' => Weather.type.to_s, 'intensity' => Weather.intensity.to_f }
    end
    out
  end

  def restore_screen!(hash)
    return unless hash.is_a?(Hash)

    if defined?(ScreenFx) && hash['tone'].is_a?(Hash)
      t = hash['tone']
      ScreenFx.tone(r: t['r'].to_i, g: t['g'].to_i, b: t['b'].to_i,
                    gray: t['gray'].to_i, frames: 0)
    end
    return unless defined?(Weather) && hash['weather'].is_a?(Hash)

    w = hash['weather']
    Weather.set(w['type'].to_s, w['intensity'].to_f)
  end

  def tone_hash(t)
    { 'r' => (t[:r] || t['r']).to_i, 'g' => (t[:g] || t['g']).to_i,
      'b' => (t[:b] || t['b']).to_i, 'gray' => (t[:gray] || t['gray']).to_i }
  end

  # ------------------------------------------------------------------- Bilder

  def pictures_snapshot
    return {} unless defined?(Pictures) && Pictures.respond_to?(:alle)

    out = {}
    Pictures.alle.each do |nummer, stand|
      next unless stand.is_a?(Hash)

      out[nummer.to_s] = {
        'datei'   => stand[:datei].to_s,
        'x'       => stand[:x].to_f, 'y' => stand[:y].to_f,
        'zoom_x'  => stand[:zoom_x].to_f, 'zoom_y' => stand[:zoom_y].to_f,
        'opacity' => stand[:opacity].to_i, 'blend' => stand[:blend].to_i,
        'origin'  => stand[:origin].to_i,
        'angle'   => stand[:angle].to_f, 'drehung' => stand[:drehung].to_f,
        'tone'    => tone_hash(stand[:tone] || {})
      }
    end
    out
  end

  def restore_pictures!(hash)
    return unless defined?(Pictures) && hash.is_a?(Hash)

    Pictures.reset if Pictures.respond_to?(:reset)
    hash.each do |nummer, stand|
      next unless stand.is_a?(Hash)

      n = nummer.to_i
      datei = feld(stand, 'datei').to_s
      next if datei.empty?

      Pictures.show(n, datei,
                    x: feld(stand, 'x').to_f, y: feld(stand, 'y').to_f,
                    zoom_x: feld(stand, 'zoom_x', 100).to_f,
                    zoom_y: feld(stand, 'zoom_y', 100).to_f,
                    opacity: feld(stand, 'opacity', 255).to_i,
                    blend: feld(stand, 'blend', 0).to_i,
                    origin: feld(stand, 'origin', 0).to_i)
      drehung = feld(stand, 'drehung', 0).to_f
      Pictures.rotate(n, speed: drehung) if drehung != 0.0 && Pictures.respond_to?(:rotate)
      tone = feld(stand, 'tone')
      if tone.is_a?(Hash) && tone.values.any? { |v| v.to_i != 0 } && Pictures.respond_to?(:tint)
        Pictures.tint(n, tone: { r: tone['r'].to_i, g: tone['g'].to_i,
                                 b: tone['b'].to_i, gray: tone['gray'].to_i }, frames: 0)
      end
      # Der laufende Winkel ist kein show-Parameter; get liefert den live-Hash.
      winkel = feld(stand, 'angle', 0).to_f
      live = Pictures.respond_to?(:get) ? Pictures.get(n) : nil
      live[:angle] = winkel if live.is_a?(Hash) && winkel != 0.0
    end
  end

  # String- ODER Symbol-Schlüssel lesen (Snapshot vor/nach JSON-Roundtrip).
  def feld(hash, key, default = nil)
    return hash[key.to_s] if hash.key?(key.to_s)
    return hash[key.to_sym] if hash.key?(key.to_sym)

    default
  end
end
