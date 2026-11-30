#encoding: utf-8
# ============================================================================
#  Scene_Status (A5, XP 056-058) - ausführlicher Heldenbildschirm.
#
#  Zeigt über HP/MP hinaus die Kampfwerte (ATK/DEF/SPI/AGI), Treffer/Ausweichen
#  aus der XP-Ableitung, Ausrüstung, Zustände und einen EXP-Balken bis zur
#  nächsten Stufe. Ein gesetztes `face_key` wird als Bilddatei gezeichnet,
#  sonst bleibt es bei der farbigen Fläche (Party.face_color).
# ============================================================================

class Scene_Status < Scene_Selectable
  def titel = 'Status'

  def helden
    defined?(Party) ? Party.actors : []
  end

  def liste = helden

  def held
    helden[@index]
  end

  def listen_texte
    helden.map { |a| "#{a.name}  Lv #{a.level}  #{a.klass}" }
  end

  # XP: Ausrüstung eingerechnet - dieselben Werte wie im Kampf.
  def kampfwerte(held)
    return {} if held.nil?

    hash = held.to_h.each_with_object({}) { |(k, v), h| h[k.to_s] = v }
    abgeleitet = Combat.parameter(hash) { |art, id| Battle.equipment_def(art, id) }
    boni = Combat.ausruestung_boni(hash) { |art, id| Battle.equipment_def(art, id) }
    {
      'atk' => held.atk.to_i + boni.fetch('atk', 0),
      'def' => held.def.to_i + boni.fetch('def', 0),
      'spi' => held.spi.to_i + boni.fetch('spi', 0),
      'agi' => held.agi.to_i + boni.fetch('agi', 0),
      'hit' => abgeleitet['hit'],
      'eva' => abgeleitet['eva']
    }
  end

  # EXP-Fortschritt zur nächsten Stufe als Anteil 0.0..1.0.
  def exp_anteil(held)
    return 0.0 if held.nil?

    unten = Party.exp_fuer(held, held.level.to_i)
    oben = Party.exp_fuer(held, held.level.to_i + 1)
    spanne = oben - unten
    return 1.0 if spanne <= 0

    [[(held.exp.to_i - unten).to_f / spanne, 0.0].max, 1.0].min
  end

  def exp_text(held)
    return '' if held.nil?

    "EXP #{held.exp.to_i} / #{Party.exp_fuer(held, held.level.to_i + 1)}"
  end

  def ausruestung_texte(held)
    return [] if held.nil?

    %w[weapon armor accessory].filter_map do |slot|
      id = held.equipment[slot]
      next if id.nil? || id.to_s.empty?

      defi = Battle.equipment_def(slot, id)
      "#{slot_label(slot)}: #{defi ? (defi['name'] || id) : id}"
    end
  end

  def slot_label(slot)
    { 'weapon' => 'Waffe', 'armor' => 'Rüstung', 'accessory' => 'Accessoire' }[slot] || slot
  end

  def bestaetigen
    # XP blättert mit links/rechts; Enter bestätigt hier nur den Helden.
    klick
  end

  def cursor_bewegen
    super
    n = anzahl
    return if n.zero?

    if Rune::Input.pressed?(:left)
      @index = (@index - 1) % n
      klick
    elsif Rune::Input.pressed?(:right)
      @index = (@index + 1) % n
      klick
    end
  end

  def draw
    return unless defined?(UI)

    w = Rune::Window.width
    h = Rune::Window.height
    UI.panel(0, 0, w, h, 0x000000, 0.8)
    UI.text(48, 40, titel, UI::ACCENT, 30)
    a = held
    return UI.text(48, 110, 'Keine Helden', UI::TEXT_DIM, 18) if a.nil?

    # Gesicht: echte Bilddatei, wenn gesetzt (XP: face_name).
    if a.face_key.to_s != '' && defined?(Textures) && Textures.respond_to?(:draw_image)
      Textures.draw_image(a.face_key, 48, 96, 128, 128)
    elsif defined?(Party) && Party.respond_to?(:face_color)
      UI.panel(48, 96, 128, 128, Party.face_color(a), 1.0)
    end

    x = 200
    UI.text(x, 96, "#{a.name}   Lv #{a.level}   #{a.klass}", UI::TEXT, 24)
    UI.text(x, 132, "HP #{a.hp}/#{a.max_hp}   MP #{a.mp}/#{a.max_mp}", UI::TEXT, 18)
    werte = kampfwerte(a)
    UI.text(x, 164, "ATK #{werte['atk']}   DEF #{werte['def']}   " \
                    "SPI #{werte['spi']}   AGI #{werte['agi']}", UI::TEXT, 18)
    UI.text(x, 190, "Treffer #{werte['hit']} %   Ausweichen #{werte['eva']}", UI::TEXT, 18)
    UI.text(x, 222, exp_text(a), UI::TEXT, 18)
    # EXP-Balken.
    UI.panel(x, 248, 320, 12, 0x222222, 1.0)
    UI.panel(x, 248, (320 * exp_anteil(a)).to_i, 12, UI::ACCENT, 1.0)
    y = 280
    ausruestung_texte(a).each do |text|
      UI.text(x, y, text, UI::TEXT_DIM, 16)
      y += 22
    end
    zustaende = Party.state_names(a)
    UI.text(x, y + 8, "Zustand: #{zustaende.empty? ? 'normal' : zustaende.join(', ')}",
            UI::TEXT_DIM, 16)
    UI.text(48, h - 32, '[Links/Rechts] Held wechseln   [Esc] Zurück', UI::TEXT_DIM, 14)
  end
end
